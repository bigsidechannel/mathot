#include <float.h>
#include <math.h>
#include <mathot/steering.h>
#include <stdbool.h>

static bool valid_vec2(MtVec2 v) { return isfinite(v.x) && isfinite(v.y); }

static bool valid_agent(MtSteerAgent2 a) {
  return valid_vec2(a.position) && valid_vec2(a.velocity) &&
         isfinite(a.max_speed) && a.max_speed > 0.0F && isfinite(a.max_force) &&
         a.max_force > 0.0F;
}

// İki sonlu float değerinin farkı ve ivme ile sürenin çarpımı float'ı aşabilir.
typedef struct {
  double x, y;
} WideVec2;

static MtVec2 limited(WideVec2 v, double limit) {
  const double length = hypot(v.x, v.y);
  const double scale = length > limit ? limit / length : 1.0;
  return (MtVec2){(float)(v.x * scale), (float)(v.y * scale)};
}

static MtVec2 steer(MtSteerAgent2 agent, double x, double y) {
  return limited((WideVec2){x * agent.max_speed - agent.velocity.x,
                            y * agent.max_speed - agent.velocity.y},
                 agent.max_force);
}

static MtResult toward(MtSteerAgent2 agent, MtVec2 point, double radius,
                       bool flee, MtVec2 *out) {
  if (!out || !valid_agent(agent) || !valid_vec2(point))
    return MT_ERROR_INVALID_ARGUMENT;
  const double dx = (double)point.x - agent.position.x;
  const double dy = (double)point.y - agent.position.y;
  const double distance = hypot(dx, dy);
  if (distance <= 1e-6) {
    if (flee)
      *out = (MtVec2){agent.max_force, 0};
    else
      *out = radius > 0 ? steer(agent, 0, 0) : (MtVec2){0};
  } else {
    const double divisor = flee ? -distance : fmax(distance, radius);
    *out = steer(agent, dx / divisor, dy / divisor);
  }
  return MT_SUCCESS;
}

MtResult mt_steer2_seek(MtSteerAgent2 agent, MtVec2 target, MtVec2 *out_force) {
  return toward(agent, target, 0, false, out_force);
}

MtResult mt_steer2_flee(MtSteerAgent2 agent, MtVec2 threat, MtVec2 *out_force) {
  return toward(agent, threat, 0, true, out_force);
}

MtResult mt_steer2_arrive(MtSteerAgent2 agent, MtSteerTarget2 spec,
                          MtVec2 *out_force) {
  if (!isfinite(spec.slow_radius) || spec.slow_radius <= 0)
    return MT_ERROR_INVALID_ARGUMENT;
  return toward(agent, spec.target, spec.slow_radius, false, out_force);
}

MtResult mt_steer2_separation(MtSteerAgent2 agent, MtSteerNeighbors2 neighbors,
                              MtVec2 *out_force) {
  if (!out_force || !valid_agent(agent) || !isfinite(neighbors.radius) ||
      neighbors.radius <= 0 || (neighbors.count && !neighbors.positions))
    return MT_ERROR_INVALID_ARGUMENT;
  double x = 0, y = 0, count = 0;
  for (size_t i = 0; i < neighbors.count; ++i) {
    const MtVec2 p = neighbors.positions[i];
    if (!valid_vec2(p))
      return MT_ERROR_INVALID_ARGUMENT;
    const double dx = (double)agent.position.x - p.x;
    const double dy = (double)agent.position.y - p.y;
    const double distance = hypot(dx, dy);
    if (distance > 1e-6 && distance < neighbors.radius) {
      const double weight = 1.0 - distance / neighbors.radius;
      x += dx / distance * weight;
      y += dy / distance * weight;
      ++count;
    }
  }
  *out_force = count > 0 ? steer(agent, x / count, y / count) : (MtVec2){0};
  return MT_SUCCESS;
}

MtResult mt_steer2_integrate(MtSteerAgent2 *agent, MtVec2 steering_force,
                             float dt) {
  if (!agent || !valid_agent(*agent) || !valid_vec2(steering_force) ||
      !isfinite(dt) || dt < 0)
    return MT_ERROR_INVALID_ARGUMENT;
  if (dt == 0)
    return MT_SUCCESS;
  const MtVec2 force =
      limited((WideVec2){steering_force.x, steering_force.y}, agent->max_force);
  const MtVec2 velocity =
      limited((WideVec2){agent->velocity.x + (double)force.x * dt,
                         agent->velocity.y + (double)force.y * dt},
              agent->max_speed);
  const double x = agent->position.x + (double)velocity.x * dt;
  const double y = agent->position.y + (double)velocity.y * dt;
  if (fabs(x) > FLT_MAX || fabs(y) > FLT_MAX)
    return MT_ERROR_INVALID_ARGUMENT;
  agent->velocity = velocity;
  agent->position = (MtVec2){(float)x, (float)y};
  return MT_SUCCESS;
}
