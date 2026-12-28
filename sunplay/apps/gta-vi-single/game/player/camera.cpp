#include "game/player/camera.h"
namespace gp4 {
static float wrap(float a) {
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  return a;
}
void CameraRig::reset(const Target& t) {
  yaw = t.yaw;
  pitch = t.vehicle ? -.16f : -.14f;
  focus_ = t.p + V3{0, t.height, 0};
  dist_ = t.dist * zoom;
  free_ = 1;
  idle_ = 9;
  shotT_ = 0;
  back_ = 0;
  eye_ = focus_ - V3{sinF(yaw), 0, cosF(yaw)} * dist_;
}
void CameraRig::update(float dt, const Input& in, const Target& t, const Collision& c) {
  const bool look = fabsf(in.lookX) + fabsf(in.lookY) > 1e-5f;
  idle_ = look ? 0 : idle_ + dt;
  yaw = wrap(yaw - in.lookX);
  pitch = clampf(pitch - in.lookY, -1.35f, .62f);
  zoom = clampf(zoom * powf(1.12f, -in.wheel) * (in.on(A_ZOOMIN) ? 1 - dt : 1) * (in.on(A_ZOOMOUT) ? 1 + dt : 1), .55f, 2.6f);
  if (in.hit(A_RESETCAM)) idle_ = 9, yaw = t.yaw, pitch = -.16f;
  // En coche la camara vuelve sola detras cuando se deja de mover el raton.
  if (t.vehicle && autoCenter && idle_ > 1.3f && fabsf(t.speed) > 2) {
    const float want = t.speed < -1 ? wrap(t.yaw + PI) : t.yaw, k = fminf(1, dt * fminf((idle_ - 1.3f) * 2, 3.4f));
    yaw = wrap(yaw + wrap(want - yaw) * k);
    pitch += (-.17f - pitch) * k * .5f;
  }
  back_ += ((in.on(A_LOOKBACK) ? 1.f : 0.f) - back_) * fminf(1, dt * 14);
  // El foco sigue al objetivo con un retraso minimo en vertical: suaviza bordillos y saltos.
  const V3 f = t.p + V3{0, t.height, 0};
  if (len(f - focus_) > 12) focus_ = f;
  focus_.x = f.x, focus_.z = f.z;
  focus_.y += (f.y - focus_.y) * fminf(1, dt * 11);
  const float s = clampf(fabsf(t.speed) / 40, 0, 1);
  t_ += dt, shake_ = cine.peso > 0 ? 0 : fmaxf(0, shake_ - dt * 1.7f);   // en el plano de un accidente no tiembla
  fov_ += (fovBase + (t.vehicle ? 11 * s : 0) - fov_) * fminf(1, dt * 3);
  if (mode == CamMode::Cinema) {
    cinema(dt, t, c);
    return;
  }
  const float want = t.dist * zoom * reach * (mode == CamMode::Far ? 1.75f : 1) * (1 + .16f * s);
  dist_ += (want - dist_) * fminf(1, dt * 6);
  const float y = yaw + PI * back_;
  const V3 d{sinF(y) * cosF(pitch), sinF(pitch), cosF(y) * cosF(pitch)};
  // Pared entre el foco y la camara: se acerca de golpe y se aleja despacio.
  const V3 to = focus_ - d * dist_;
  const float k = c.ray(focus_, to, .22f), hit = k < 1 ? fmaxf(k * dist_ - .12f, .35f) / dist_ : 1;
  free_ = hit < free_ ? hit : free_ + (hit - free_) * fminf(1, dt * 3.5f);
  eye_ = focus_ - d * (dist_ * free_);
  if (!t.vehicle) {  // pegada a una pared: se levanta y se aparta un poco para no taparse con la nuca
    const float q = clampf((1.5f - dist_ * free_) / 1.2f, 0, 1);
    const V3 up = eye_ + V3{-d.z * .35f, .42f, d.x * .35f} * q;
    eye_ = eye_ + (up - eye_) * c.ray(eye_, up, .1f);
  }
  GroundHit g;
  if (c.ground(eye_.x, eye_.z, eye_.y + 1.5f, g) && eye_.y < g.y + .3f) eye_.y = g.y + .3f;
}
// Planos fijos junto al recorrido que se renuevan solos.
void CameraRig::cinema(float dt, const Target& t, const Collision& c) {
  shotT_ -= dt;
  const V3 to = shot_ - focus_;
  if (shotT_ <= 0 || len(to) > 55 || c.ray(focus_, shot_) < .97f) {
    for (int i = 0; i < 8; ++i) {
      ++shotN_;
      const float a = t.yaw + (shotN_ & 1 ? .5f : -.6f) + (shotN_ % 3) * .4f, d = t.vehicle ? 9 + fabsf(t.speed) * 1.1f : 6;
      V3 p = focus_ + V3{sinF(a) * d, 0, cosF(a) * d};
      GroundHit g;
      if (!c.ground(p.x, p.z, p.y + 6, g)) continue;
      p.y = g.y + (shotN_ % 4 == 0 ? 4.5f : shotN_ % 4 == 2 ? .7f : 1.8f);
      if (c.ray(focus_, p, .3f) < 1 && i < 7) continue;
      shot_ = p;
      break;
    }
    shotT_ = 6;
  }
  eye_ = shot_;
}
Camera CameraRig::camera() const {
  if (forced) return manual;
  Camera k;
  k.eye = eye_;
  k.at = focus_;
  if (shake_ > 0 && cine.peso <= 0) {
    const float a = shake_ * shake_ * shakeK * .5f;
    k.at = k.at + V3{sinF(t_ * 47) * a, sinF(t_ * 61 + 1) * a, sinF(t_ * 53 + 2) * a}, k.eye = k.eye + V3{sinF(t_ * 51 + 3) * a * .4f, sinF(t_ * 43) * a * .4f, 0};
  }
  if (len(k.at - k.eye) < .05f) k.at = k.eye + V3{sinF(yaw), 0, cosF(yaw)};
  k.fovY = mode == CamMode::Cinema ? 42 : fov_;
  if (cine.peso > 0) k.eye = lerp(k.eye, cine.eye, cine.peso), k.at = lerp(k.at, cine.at, cine.peso), k.fovY = mix(k.fovY, cine.fov, cine.peso);
  k.zNear = .22f;
  k.zFar = 1100;
  return k;
}
}  // namespace gp4
