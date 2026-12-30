#include <mathot/behavior.h>

static bool is_composite_kind(MtBtNodeKind kind) {
  return kind == MT_BT_SEQUENCE || kind == MT_BT_SELECTOR ||
         kind == MT_BT_INVERTER;
}

static bool creates_cycle(const MtBtTree *tree, MtBtLinkSpec link) {
  bool visited[MT_BT_MAX_NODES] = {false};
  uint16_t stack[MT_BT_MAX_NODES] = {0};
  uint32_t top = 0U;
  stack[top++] = link.child_id;
  visited[link.child_id] = true;
  while (top > 0U) {
    const uint16_t cur = stack[--top];
    if (cur == link.parent_id) {
      return true;
    }
    const MtBtNode *node = &tree->nodes[cur];
    const uint16_t count = node->child_count <= MT_BT_MAX_CHILDREN
                               ? node->child_count
                               : MT_BT_MAX_CHILDREN;
    for (uint16_t i = 0U; i < count; ++i) {
      const uint16_t next = node->children[i];
      if (next < tree->node_count && !visited[next]) {
        visited[next] = true;
        stack[top++] = next;
      }
    }
  }
  return false;
}

static MtBtStatus eval_node(const MtBtTree *tree, uint16_t node_id,
                            void *blackboard, uint32_t depth) {
  if (depth > MT_BT_MAX_NODES || tree->node_count > MT_BT_MAX_NODES ||
      node_id >= tree->node_count) {
    return MT_BT_FAILURE;
  }
  const MtBtNode *node = &tree->nodes[node_id];
  if (node->child_count > MT_BT_MAX_CHILDREN) {
    return MT_BT_FAILURE;
  }
  switch (node->kind) {
  case MT_BT_LEAF:
    return node->leaf_fn ? node->leaf_fn(blackboard) : MT_BT_FAILURE;
  case MT_BT_SEQUENCE:
    for (uint16_t i = 0U; i < node->child_count; ++i) {
      const MtBtStatus st =
          eval_node(tree, node->children[i], blackboard, depth + 1U);
      if (st != MT_BT_SUCCESS) {
        return st;
      }
    }
    return MT_BT_SUCCESS;
  case MT_BT_SELECTOR:
    for (uint16_t i = 0U; i < node->child_count; ++i) {
      const MtBtStatus st =
          eval_node(tree, node->children[i], blackboard, depth + 1U);
      if (st != MT_BT_FAILURE) {
        return st;
      }
    }
    return MT_BT_FAILURE;
  case MT_BT_INVERTER: {
    if (node->child_count == 0U) {
      return MT_BT_FAILURE;
    }
    const MtBtStatus st =
        eval_node(tree, node->children[0], blackboard, depth + 1U);
    if (st == MT_BT_SUCCESS) {
      return MT_BT_FAILURE;
    }
    if (st == MT_BT_FAILURE) {
      return MT_BT_SUCCESS;
    }
    return MT_BT_RUNNING;
  }
  default:
    return MT_BT_FAILURE;
  }
}

void mt_bt_init(MtBtTree *tree) {
  if (!tree) {
    return;
  }
  tree->node_count = 0U;
  tree->root_index = 0U;
}

MtResult mt_bt_add_leaf(MtBtTree *tree, MtBtLeafFn fn, uint16_t *out_id) {
  if (!tree || !fn || !out_id || tree->node_count > MT_BT_MAX_NODES) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (tree->node_count == MT_BT_MAX_NODES) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  const uint16_t id = tree->node_count;
  tree->nodes[id] = (MtBtNode){
      .kind = MT_BT_LEAF,
      .leaf_fn = fn,
      .child_count = 0U,
  };
  tree->node_count += 1U;
  *out_id = id;
  return MT_SUCCESS;
}

MtResult mt_bt_add_composite(MtBtTree *tree, MtBtNodeKind kind,
                             uint16_t *out_id) {
  if (!tree || !out_id || !is_composite_kind(kind) ||
      tree->node_count > MT_BT_MAX_NODES) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (tree->node_count == MT_BT_MAX_NODES) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  const uint16_t id = tree->node_count;
  tree->nodes[id] = (MtBtNode){
      .kind = kind,
      .leaf_fn = NULL,
      .child_count = 0U,
  };
  tree->node_count += 1U;
  *out_id = id;
  return MT_SUCCESS;
}

MtResult mt_bt_attach(MtBtTree *tree, MtBtLinkSpec link) {
  if (!tree || tree->node_count > MT_BT_MAX_NODES ||
      link.parent_id >= tree->node_count || link.child_id >= tree->node_count ||
      link.parent_id == link.child_id) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtBtNode *parent = &tree->nodes[link.parent_id];
  if (!is_composite_kind(parent->kind) ||
      parent->child_count > MT_BT_MAX_CHILDREN) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const uint16_t limit =
      parent->kind == MT_BT_INVERTER ? 1U : MT_BT_MAX_CHILDREN;
  if (parent->child_count >= limit) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  if (creates_cycle(tree, link)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  parent->children[parent->child_count] = link.child_id;
  parent->child_count += 1U;
  return MT_SUCCESS;
}

MtResult mt_bt_set_root(MtBtTree *tree, uint16_t root_id) {
  if (!tree || tree->node_count > MT_BT_MAX_NODES ||
      root_id >= tree->node_count) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  tree->root_index = root_id;
  return MT_SUCCESS;
}

MtResult mt_bt_tick(const MtBtTree *tree, void *blackboard,
                    MtBtStatus *out_status) {
  if (!tree || !out_status || tree->node_count == 0U ||
      tree->node_count > MT_BT_MAX_NODES ||
      tree->root_index >= tree->node_count) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_status = eval_node(tree, tree->root_index, blackboard, 0U);
  return MT_SUCCESS;
}
