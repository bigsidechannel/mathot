#include "check.h"
#include <float.h>
#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>

int main(void) {
  MtSteerAgent2 agent = {
      .position = {0.0F, 0.0F},
      .velocity = {0.0F, 0.0F},
      .max_speed = 10.0F,
      .max_force = 20.0F,
  };
  MtVec2 f = {0};

  /* Seek hedefe (+X) cekmeli */
  if (mt_steer2_seek(agent, (MtVec2){10.0F, 0.0F}, &f) != MT_SUCCESS ||
      !(f.x > 0.0F && fabsf(f.y) < 1e-4F)) {
    fputs("steering: seek yonu hatali\n", stderr);
    return 1;
  }

  /* Flee tehditten (-X) kacirmali */
  if (mt_steer2_flee(agent, (MtVec2){5.0F, 0.0F}, &f) != MT_SUCCESS ||
      !(f.x < 0.0F)) {
    fputs("steering: flee yonu hatali\n", stderr);
    return 2;
  }

  /* Arrive yavaslama yaricapi icinde daha dusuk ivme uretmeli */
  MtVec2 f_far = {0};
  MtVec2 f_near = {0};
  if (mt_steer2_arrive(agent, (MtSteerTarget2){{10.0F, 0.0F}, 4.0F}, &f_far) !=
          MT_SUCCESS ||
      mt_steer2_arrive(agent, (MtSteerTarget2){{1.0F, 0.0F}, 4.0F}, &f_near) !=
          MT_SUCCESS ||
      !(f_near.x > 0.0F && f_near.x < f_far.x)) {
    fputs("steering: arrive yavaslama hatali\n", stderr);
    return 3;
  }

  /* Separation sagdaki komsudan sola (-X) itmeli */
  const MtVec2 neighbors[2] = {{1.0F, 0.0F}, {20.0F, 0.0F}};
  if (mt_steer2_separation(agent, (MtSteerNeighbors2){neighbors, 2U, 3.0F},
                           &f) != MT_SUCCESS ||
      !(f.x < 0.0F)) {
    fputs("steering: separation yonu hatali\n", stderr);
    return 4;
  }

  /* Entegrasyon hizi max_speed ile sinirlamali */
  if (mt_steer2_integrate(&agent, (MtVec2){100.0F, 0.0F}, 1.0F) != MT_SUCCESS ||
      !(agent.velocity.x <= 10.01F && agent.position.x > 0.0F)) {
    fputs("steering: entegrasyon siniri hatali\n", stderr);
    return 5;
  }
  agent.position = (MtVec2){-FLT_MAX, 0};
  agent.velocity = (MtVec2){0};
  CHECK(mt_steer2_seek(agent, (MtVec2){FLT_MAX, 0}, &f) == MT_SUCCESS);
  CHECK(f.x == 10 && f.y == 0);
  agent.max_force = 1e-9f;
  agent.max_speed = 1e-7f;
  CHECK(mt_steer2_seek(agent, (MtVec2){0, 0}, &f) == MT_SUCCESS);
  CHECK(f.x > 0 && f.x <= agent.max_force);
  agent.max_force = 10;
  agent.max_speed = 10;
  CHECK(mt_steer2_integrate(&agent, (MtVec2){-10, 0}, FLT_MAX) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(agent.position.x == -FLT_MAX && agent.velocity.x == 0);
  CHECK(mt_steer2_flee(agent, (MtVec2){FLT_MAX, 0}, &f) == MT_SUCCESS &&
        f.x == -10);
  CHECK(mt_steer2_integrate(&agent, (MtVec2){FLT_MAX, 0}, 0) == MT_SUCCESS);
  CHECK(agent.position.x == -FLT_MAX && agent.velocity.x == 0);
  CHECK(mt_steer2_separation(agent, (MtSteerNeighbors2){NULL, 1, 1}, &f) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(f.x == -10);
  return 0;
}
