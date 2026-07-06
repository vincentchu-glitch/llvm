//===- Normalize.cpp - Transforms IR into a normal form ---------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "mlir/IR/Attributes.h"
#include "mlir/IR/Block.h"
#include "mlir/IR/Dominance.h"
#include "mlir/IR/Location.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OpDefinition.h"
#include "mlir/IR/Operation.h"
#include "mlir/IR/OperationSupport.h"
#include "mlir/IR/PatternMatch.h"
#include "mlir/IR/Region.h"
#include "mlir/IR/Value.h"
#include "mlir/IR/Visitors.h"
#include "mlir/Interfaces/CallInterfaces.h"
#include "mlir/Interfaces/FunctionInterfaces.h"
#include "mlir/Interfaces/SideEffectInterfaces.h"
#include "mlir/Pass/Pass.h"
#include "mlir/Support/WalkResult.h"
#include "mlir/Transforms/CommutativityUtils.h"
#include "mlir/Transforms/GreedyPatternRewriteDriver.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/DebugLog.h"
#include <cstdint>

using namespace mlir;

namespace mlir {
#define GEN_PASS_DEF_NORMALIZEPASS
#include "mlir/Transforms/Passes.h.inc"
} // namespace mlir

#define DEBUG_TYPE "normalize"

namespace {

class Normalize {
public:
  Normalize(IRRewriter &rewriter, DominanceInfo &domInfo)
      : rewriter(rewriter), domInfo(domInfo) {}
  /// Collect a vector of output ops within in \p root.
  void collectOutputs(Operation *root);

  /// Reorders ops by walking up the tree from each operand of an output op and
  /// reducing the def-use distance. This method assumes that output ops were
  /// collected top-down, otherwise the def-use chain may be broken. This method
  /// is a wrapper for recursive reorderOutput().
  void reorderOutputs();

  /// Assigns unique, sequential names (e.g., "a0", "a1") to all block arguments
  /// within \p root.
  void nameBlockArguments(Operation *root);

  /// Assigns unique, sequential names to all collected output operations.
  void nameOperations();

  /// Fold the operation name within \p root.
  void foldOperationsName(Operation *root);

  /// Greedily applies commutativity patterns using \p root to define the
  /// transformation scope.
  LogicalResult sortCommutativeOperands(Operation *root);

private:
  /// Reorders operations along the def-use chain from left to right, bottom to
  /// top, starting from \p producer.
  void reorderOutput(Operation *producer);

  /// Returns true if the \p is a terminator or contains memory/side effects.
  bool isOutput(Operation *op);

  /// Returns true if the \p op is an initial operation (has no operands or only
  /// constant-like operands).
  bool isInitialOpeartion(Operation *op);
  void nameOpeartion(Operation *op, SmallPtrSet<Operation *, 32> &visited);
  void nameAsInitialOpeartion(Operation *op,
                              SmallPtrSet<Operation *, 32> &visited);

  void nameAsRegularOpeartion(Operation *op,
                              SmallPtrSet<Operation *, 32> &visited);
  SetVector<int> getOutputFootprint(Operation *op,
                                    SmallPtrSet<Operation *, 32> &visited);
  void foldOperationName(Operation *op);
  IRRewriter &rewriter;
  DominanceInfo &domInfo;
  SmallVector<Operation *> outputs;
  // Random constant for hashing, so the state isn't zero.
  const uint64_t magicHashConstant = 0x6acaa36bef8325c5ULL;
};

// Frozen mixer; basic-block names derived from these hashes appear in
// the normalized IR text and must be deterministic across processes
// for the normalizer's "compare normalized IR" workflow to work.
static constexpr uint64_t hash_16_bytes(uint64_t Low, uint64_t High) {
  const uint64_t kMul = 0x9ddfea08eb382d69ULL;
  uint64_t A = (Low ^ High) * kMul;
  A ^= (A >> 47);
  uint64_t B = (High ^ A) * kMul;
  B ^= (B >> 47);
  B *= kMul;
  return B;
}

/// Computes the 64-bit FNV-1a hash value of the given string \p data.
static constexpr uint64_t strHash(std::string_view data) noexcept {
  const uint64_t fnvOffset = 0xcbf29ce484222325ULL;
  const uint64_t fnvPrime = 0x100000001b3ULL;
  uint64_t hash = fnvOffset;
  for (const auto &c : data) {
    hash ^= static_cast<uint64_t>(c);
    hash *= fnvPrime;
  }
  return hash;
}

bool Normalize::isOutput(Operation *op) {
  if (!op)
    return false;
  return !isMemoryEffectFree(op) || op->hasTrait<OpTrait::IsTerminator>();
}

void Normalize::collectOutputs(Operation *root) {
  root->walk([&](Operation *op) {
    if (op == root)
      return WalkResult::advance();
    if (isOutput(op)) {
      LDBG() << "insert " << OpWithFlags(op, OpPrintingFlags().skipRegions())
             << " to outputs";
      outputs.push_back(op);
    }
    return WalkResult::advance();
  });
}

Operation *getDominateOp(const SmallVectorImpl<Operation *> &ops,
                         const DominanceInfo &domInfo) {
  if (ops.empty())
    return {};
  Operation *curDomOp = ops.front();
  for (size_t i = 1, e = ops.size(); i < e; ++i) {
    bool dominateA = domInfo.dominates(ops[i], curDomOp);
    if (dominateA) {
      LDBG() << OpWithFlags(ops[i], OpPrintingFlags().skipRegions())
             << "\ndominate\n"
             << OpWithFlags(curDomOp, OpPrintingFlags().skipRegions());
      curDomOp = ops[i];
      continue;
    }
    bool dominateB = domInfo.dominates(curDomOp, ops[i]);
    if (!dominateB) {
      LDBG() << OpWithFlags(ops[i], OpPrintingFlags().skipRegions())
             << "\nand\n"
             << OpWithFlags(curDomOp, OpPrintingFlags().skipRegions())
             << "\ndo not dominate each other";
      return {};
    }
  }
  return curDomOp;
}

void Normalize::reorderOutput(Operation *producer) {
  if (!isPure(producer))
    return;
  SmallVector<Operation *> users(producer->getUsers());
  if (Operation *domOp = getDominateOp(users, domInfo)) {
    rewriter.moveOpBefore(producer, domOp);
    for (Value operand : producer->getOperands())
      if (Operation *defineOp = operand.getDefiningOp())
        reorderOutput(defineOp);
  }
}

void Normalize::reorderOutputs() {
  SmallPtrSet<Operation *, 16> visited;
  for (Operation *output : outputs) {
    for (Value operand : output->getOperands()) {
      if (Operation *defineOp = operand.getDefiningOp();
          defineOp && !visited.contains(defineOp)) {
        visited.insert(defineOp);
        reorderOutput(defineOp);
      }
    }
  }
}

bool Normalize::isInitialOpeartion(Operation *op) {
  for (Value operand : op->getOperands()) {
    if (Operation *define = operand.getDefiningOp();
        !define || !define->hasTrait<OpTrait::ConstantLike>())
      return false;
  }
  return true;
}

SetVector<int>
Normalize::getOutputFootprint(Operation *op,
                              SmallPtrSet<Operation *, 32> &visited) {
  SetVector<int> outputs;
  if (visited.count(op))
    return outputs;
  visited.insert(op);

  if (isOutput(op)) {
    int count = 0;
    do {
      Region *parentRegion = op->getParentRegion();
      int distance = 0;
      for (Operation &curOp : parentRegion->getOps()) {
        if (&curOp == op)
          break;
        ++distance;
      }
      count += distance;
      op = parentRegion->getParentOp();
      if (isa<FunctionOpInterface>(op))
        break;
    } while (!isa<FunctionOpInterface>(op));
    outputs.insert(count);
    return outputs;
  }

  for (Operation *user : op->getUsers()) {
    SetVector<int> outputsUser = getOutputFootprint(user, visited);
    outputs.insert(outputsUser.begin(), outputsUser.end());
  }
  return outputs;
}

void appendCallAndOperandNames(Operation *op, SmallString<512> &name,
                               SmallVectorImpl<StringRef> &operandNames) {
  // In case of CallInst, consider callee in the instruction name.
  if (auto callOp = dyn_cast<CallOpInterface>(op))
    if (auto funcOp = dyn_cast<FunctionOpInterface>(callOp.resolveCallable()))
      name.append(funcOp.getNameAttr());

  if (operandNames.size() > 0) {
    name.append("$-");
    for (size_t i = 0, e = operandNames.size(); i < e; ++i) {
      name.append(operandNames[i]);
      if (i < e - 1)
        name.append(".");
    }
    name.append("-$");
  }
  NameLoc loc = NameLoc::get(StringAttr::get(op->getContext(), name));
  LDBG() << "set NameLoc: " << loc
         << "\nfor: " << OpWithFlags(op, OpPrintingFlags().skipRegions());
  op->setLoc(loc);
}

void Normalize::nameAsInitialOpeartion(Operation *op,
                                       SmallPtrSet<Operation *, 32> &visited) {
  // Operation operands for further sorting.
  SmallVector<StringRef, 4> operandNames;
  for (Value operand : op->getOperands()) {
    if (Operation *define = operand.getDefiningOp())
      nameOpeartion(define, visited);
    if (NameLoc loc = dyn_cast<NameLoc>(operand.getLoc()))
      operandNames.push_back(loc.getName());
  }

  if (op->use_empty())
    return;

  // Initialize to a magic constant, so the state isn't zero.
  uint64_t hash = magicHashConstant;

  // Consider instruction's opcode in the hash.
  hash = hash_16_bytes(hash, strHash(op->getName().getStringRef().str()));

  // Get output footprint for \p op.
  SmallPtrSet<Operation *, 32> visitedOutputFoot;
  SetVector<int> outputFootprint = getOutputFootprint(op, visitedOutputFoot);
  LDBG() << "getOutputFootprint success";

  // Consider output footprint in the hash.
  for (const int &output : outputFootprint)
    hash = hash_16_bytes(hash, output);

  hash = hash_16_bytes(
      hash, std::distance(op->getBlock()->begin(), op->getIterator()));

  // Base operation name.
  SmallString<512> name;
  name.append("vl" + std::to_string(hash).substr(0, 5));

  // Append call and operand name.
  appendCallAndOperandNames(op, name, operandNames);
}

void Normalize::nameAsRegularOpeartion(Operation *op,
                                       SmallPtrSet<Operation *, 32> &visited) {
  SmallVector<StringRef, 2> operandNames;
  for (Value operand : op->getOperands()) {
    if (Operation *define = operand.getDefiningOp())
      nameOpeartion(define, visited);
    if (NameLoc loc = dyn_cast<NameLoc>(operand.getLoc())) {
      operandNames.push_back(loc.getName());
    }
  }

  if (op->use_empty())
    return;

  // Initialize to a magic constant, so the state isn't zero.
  uint64_t hash = magicHashConstant;

  // Consider operation opcode in the hash.
  uint64_t ophash = strHash(op->getName().getStringRef().str());
  hash = hash_16_bytes(hash, ophash);

  // Operand opcodes for further sorting (commutative).
  SmallVector<int, 4> operandsOpcodes;

  for (Value operand : op->getOperands())
    if (Operation *define = operand.getDefiningOp())
      hash =
          hash_16_bytes(hash, strHash(define->getName().getStringRef().str()));

  hash = hash_16_bytes(
      hash, std::distance(op->getBlock()->begin(), op->getIterator()));

  // Base operation name.
  SmallString<512> name;
  name.append("op" + std::to_string(hash).substr(0, 5));

  // Append call and operand name.
  appendCallAndOperandNames(op, name, operandNames);
}

void Normalize::nameOpeartion(Operation *op,
                              SmallPtrSet<Operation *, 32> &visited) {
  if (visited.count(op))
    return;
  visited.insert(op);
  LDBG() << "rename : " << OpWithFlags(op, OpPrintingFlags().skipRegions());

  // Determine the type of instruction to name.
  if (isInitialOpeartion(op)) {
    // This is an initial instruction.
    nameAsInitialOpeartion(op, visited);
  } else {
    // This must be a regular instruction.
    nameAsRegularOpeartion(op, visited);
  }
}

void Normalize::nameOperations() {
  SmallPtrSet<Operation *, 32> visited;
  for (Operation *op : outputs)
    nameOpeartion(op, visited);
}

void Normalize::nameBlockArguments(Operation *root) {
  size_t argumentCount = 0;
  MLIRContext *context = root->getContext();
  root->walk<WalkOrder::PreOrder>([&](Block *b) {
    for (auto argument : b->getArguments()) {
      NameLoc loc =
          NameLoc::get(StringAttr::get(context, "a" + Twine(argumentCount++)));
      argument.setLoc(loc);
    }
    return;
  });
}

void Normalize::foldOperationName(Operation *op) {
  NameLoc loc = dyn_cast<NameLoc>(op->getLoc());
  if (!loc || loc.getName().empty() || loc.getName().str().substr(0, 2) != "op")
    return;

  SmallString<512> name;
  name.append(loc.getName().str().substr(0, 7));
  name.append("$-");
  for (size_t i = 0, e = op->getNumOperands(); i < e; ++i) {
    if (NameLoc loc = dyn_cast<NameLoc>(op->getOperand(i).getLoc()))
      name.append(loc.getName().str().substr(0, 7));
    if (i < e - 1)
      name.append(".");
  }
  name.append("-$");

  loc = NameLoc::get(StringAttr::get(op->getContext(), name));
  LDBG() << "set NameLoc: " << loc
         << "\nfor: " << OpWithFlags(op, OpPrintingFlags().skipRegions());
  op->setLoc(loc);
}

void Normalize::foldOperationsName(Operation *root) {
  root->walk<WalkOrder::PreOrder>(
      [&](Operation *op) { foldOperationName(op); });
}

LogicalResult Normalize::sortCommutativeOperands(Operation *root) {
  MLIRContext *context = root->getContext();
  RewritePatternSet patterns(context);
  populateCommutativityUtilsPatterns(patterns);
  if (failed(applyPatternsGreedily(root, std::move(patterns))))
    return failure();
  return success();
}

struct NormalizePass : public impl::NormalizePassBase<NormalizePass> {
  using impl::NormalizePassBase<NormalizePass>::NormalizePassBase;
  void runOnOperation() override;
};
} // namespace

void NormalizePass::runOnOperation() {
  DominanceInfo &domInfo = getAnalysis<DominanceInfo>();
  IRRewriter rewriter(&getContext());
  Normalize normalize(rewriter, domInfo);
  if (failed(normalize.sortCommutativeOperands(getOperation())))
    signalPassFailure();
  normalize.collectOutputs(getOperation());
  normalize.reorderOutputs();
  normalize.nameBlockArguments(getOperation());
  normalize.nameOperations();
  normalize.foldOperationsName(getOperation());

  // Since we only changed the positions of the operations, `DominanceInfo` and
  // `PostDominanceInfo` are marked as preserved.
  markAnalysesPreserved<DominanceInfo, PostDominanceInfo>();
}
