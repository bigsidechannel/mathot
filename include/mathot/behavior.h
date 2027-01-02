#ifndef MATHOT_BEHAVIOR_H
#define MATHOT_BEHAVIOR_H

#include <mathot/ai_physics2.h>
#include <mathot/log.h>
#include <stddef.h>
#include <stdint.h>

/** @file behavior.h
 * @brief Fixed-capacity, allocation-free artificial intelligence behavior tree
 * (Behavior Tree: Leaf, Sequence, Selector, Inverter).
 */

/** @brief Maximum number of nodes in a behavior tree. */
#define MT_BT_MAX_NODES 64U

/** @brief Maximum number of child nodes of a composite node. */
#define MT_BT_MAX_CHILDREN 8U

/** @brief Behavior tree node type. */
typedef enum {
  MT_BT_LEAF = 0,     /**< Leaf task/condition function. */
  MT_BT_SEQUENCE = 1, /**< All child nodes must succeed (AND). */
  MT_BT_SELECTOR = 2, /**< Stops at the first successful child (OR). */
  MT_BT_INVERTER = 3  /**< Inverts the child node result. */
} MtBtNodeKind;

/** @brief Leaf node execution callback function. */
typedef MtBtStatus (*MtBtLeafFn)(void *blackboard);

/** @brief Single node in a behavior tree. */
typedef struct {
  MtBtNodeKind kind;    /**< Node type. */
  MtBtLeafFn leaf_fn;   /**< Leaf function (only for MT_BT_LEAF). */
  uint16_t child_count; /**< Number of attached child nodes. */
  /** Child node indices. */
  uint16_t children[MT_BT_MAX_CHILDREN];
} MtBtNode;

/** @brief Fixed-capacity deterministic behavior tree. */
typedef struct {
  /** Node storage. */
  MtBtNode nodes[MT_BT_MAX_NODES];
  uint16_t node_count; /**< Number of added nodes. */
  uint16_t root_index; /**< Root node index. */
} MtBtTree;

/** @brief Parent-child node link input. */
typedef struct {
  uint16_t parent_id; /**< Composite parent node index. */
  uint16_t child_id;  /**< Child node index to attach. */
} MtBtLinkSpec;

/**
 * @brief Initializes the behavior tree in an empty state.
 * @param tree Tree to initialize. NULL is a no-op.
 */
void mt_bt_init(MtBtTree *tree);

/**
 * @brief Adds a new leaf node to the tree.
 * @param tree Active tree.
 * @param fn Leaf execution function (must not be NULL).
 * @param out_id Index of the created node.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid input, or
 * MT_ERROR_OUT_OF_MEMORY if the tree is full.
 */
MtResult mt_bt_add_leaf(MtBtTree *tree, MtBtLeafFn fn, uint16_t *out_id);

/**
 * @brief Adds a composite (Sequence, Selector, Inverter) node to the tree.
 * @param tree Active tree.
 * @param kind Composite node type (must not be MT_BT_LEAF).
 * @param out_id Index of the created node.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid input, or
 * MT_ERROR_OUT_OF_MEMORY if the tree is full.
 */
MtResult mt_bt_add_composite(MtBtTree *tree, MtBtNodeKind kind,
                             uint16_t *out_id);

/**
 * @brief Attaches a child node to a composite parent node.
 * @param tree Active tree.
 * @param link Parent and child node indices.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid input, or
 * MT_ERROR_OUT_OF_MEMORY if the child capacity is full.
 */
MtResult mt_bt_attach(MtBtTree *tree, MtBtLinkSpec link);

/**
 * @brief Sets the root node of the tree.
 * @param tree Active tree.
 * @param root_id Valid node index.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_bt_set_root(MtBtTree *tree, uint16_t root_id);

/**
 * @brief Executes one step of the behavior tree starting from the root node.
 * @param tree Active tree.
 * @param blackboard State context passed to leaf functions (may be NULL).
 * @param out_status Return status of the root node.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid/empty tree.
 */
MtResult mt_bt_tick(const MtBtTree *tree, void *blackboard,
                    MtBtStatus *out_status);

#endif
