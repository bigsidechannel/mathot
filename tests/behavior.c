#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>

typedef struct {
  int hp;
  int ammo;
  int attacked;
  int retreated;
} AgentBb;

static MtBtStatus has_ammo(void *bb) {
  return ((AgentBb *)bb)->ammo > 0 ? MT_BT_SUCCESS : MT_BT_FAILURE;
}

static MtBtStatus is_low_hp(void *bb) {
  return ((AgentBb *)bb)->hp < 30 ? MT_BT_SUCCESS : MT_BT_FAILURE;
}

static MtBtStatus do_attack(void *bb) {
  AgentBb *a = (AgentBb *)bb;
  a->ammo -= 1;
  a->attacked += 1;
  return MT_BT_SUCCESS;
}

static MtBtStatus do_retreat(void *bb) {
  ((AgentBb *)bb)->retreated += 1;
  return MT_BT_RUNNING;
}

int main(void) {
  MtBtTree bt = {0};
  mt_bt_init(&bt);

  uint16_t root = 0U;
  uint16_t seq_attack = 0U;
  uint16_t inv_low = 0U;
  uint16_t leaf_low = 0U;
  uint16_t leaf_ammo = 0U;
  uint16_t leaf_atk = 0U;
  uint16_t leaf_ret = 0U;

  if (mt_bt_add_composite(&bt, (MtBtNodeKind)99, &root) !=
      MT_ERROR_INVALID_ARGUMENT) {
    return 1;
  }
  if (mt_bt_add_composite(&bt, MT_BT_SELECTOR, &root) != MT_SUCCESS ||
      mt_bt_add_composite(&bt, MT_BT_SEQUENCE, &seq_attack) != MT_SUCCESS ||
      mt_bt_add_composite(&bt, MT_BT_INVERTER, &inv_low) != MT_SUCCESS ||
      mt_bt_add_leaf(&bt, is_low_hp, &leaf_low) != MT_SUCCESS ||
      mt_bt_add_leaf(&bt, has_ammo, &leaf_ammo) != MT_SUCCESS ||
      mt_bt_add_leaf(&bt, do_attack, &leaf_atk) != MT_SUCCESS ||
      mt_bt_add_leaf(&bt, do_retreat, &leaf_ret) != MT_SUCCESS) {
    return 2;
  }
  /* root = Selector( Sequence(Inverter(is_low_hp), has_ammo, do_attack),
   * do_retreat ) */
  if (mt_bt_attach(&bt, (MtBtLinkSpec){inv_low, leaf_low}) != MT_SUCCESS ||
      mt_bt_attach(&bt, (MtBtLinkSpec){seq_attack, inv_low}) != MT_SUCCESS ||
      mt_bt_attach(&bt, (MtBtLinkSpec){seq_attack, leaf_ammo}) != MT_SUCCESS ||
      mt_bt_attach(&bt, (MtBtLinkSpec){seq_attack, leaf_atk}) != MT_SUCCESS ||
      mt_bt_attach(&bt, (MtBtLinkSpec){root, seq_attack}) != MT_SUCCESS ||
      mt_bt_attach(&bt, (MtBtLinkSpec){root, leaf_ret}) != MT_SUCCESS ||
      mt_bt_set_root(&bt, root) != MT_SUCCESS) {
    return 3;
  }

  /* Dongu olusturan baglanti (root -> seq_attack -> root) reddedilmeli */
  if (mt_bt_attach(&bt, (MtBtLinkSpec){seq_attack, root}) !=
      MT_ERROR_INVALID_ARGUMENT) {
    fputs("behavior: dongu reddedilmedi\n", stderr);
    return 4;
  }

  AgentBb agent = {.hp = 100, .ammo = 1, .attacked = 0, .retreated = 0};
  MtBtStatus st = MT_BT_FAILURE;
  /* 1. adim: HP yuksek ve cephane var -> saldir (SUCCESS) */
  if (mt_bt_tick(&bt, &agent, &st) != MT_SUCCESS || st != MT_BT_SUCCESS ||
      agent.attacked != 1 || agent.ammo != 0) {
    fputs("behavior: saldiri dali hatali\n", stderr);
    return 5;
  }
  /* 2. adim: Cephane bitti -> geri cekil (RUNNING) */
  if (mt_bt_tick(&bt, &agent, &st) != MT_SUCCESS || st != MT_BT_RUNNING ||
      agent.retreated != 1) {
    fputs("behavior: geri cekilme dali hatali\n", stderr);
    return 6;
  }

  /* Bozuk node_count ve child_count sinir korumasi */
  MtBtTree bad_bt = bt;
  bad_bt.node_count = MT_BT_MAX_NODES + 1U;
  if (mt_bt_tick(&bad_bt, &agent, &st) != MT_ERROR_INVALID_ARGUMENT ||
      mt_bt_set_root(&bad_bt, root) != MT_ERROR_INVALID_ARGUMENT) {
    return 7;
  }
  MtBtTree bad_child_bt = bt;
  bad_child_bt.nodes[root].child_count = MT_BT_MAX_CHILDREN + 1U;
  if (mt_bt_tick(&bad_child_bt, &agent, &st) != MT_SUCCESS ||
      st != MT_BT_FAILURE) {
    return 8;
  }

  /* Buyuk yon vektorlu daire isin testi (float kare tasmasi olmamali) */
  MtRayHit2 hit = {0};
  const MtRay2 huge_dir_ray = {
      .origin = {0.0F, 0.0F},
      .direction = {1.0e20F, 0.0F},
      .max_dist = 20.0F,
  };
  if (mt_raycast_circle2(huge_dir_ray, (MtCircle2){{10.0F, 0.0F}, 2.0F},
                         &hit) != MT_SUCCESS ||
      !hit.hit || fabsf(hit.distance - 8.0F) > 1e-3F ||
      fabsf(hit.normal.x + 1.0F) > 1e-3F) {
    fputs("behavior: buyuk yon vektorlu daire isini hatali\n", stderr);
    return 9;
  }
  return 0;
}
