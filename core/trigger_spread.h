
// ================================================================================
// TG Links: bot=t.me/imguisource_bot main=t.me/ImGui_Source_FIXNEY extra=t.me/il2cpp_src
// ================================================================================

#pragma once
// Nuar sub_2584B7C (0x2584B7C): итоговый угол разброса. Чистая математика, без доступа к игре.
// base — базовый разброс из игры (слот off_33EBCF8, пока не подключён), mult/add — из профиля оружия.
#include <cmath>
namespace trigger {
// Возвращает false там, где Nuar возвращает 0 (значение не годится); иначе out = base*mult + (use_add ? add : 0).
inline bool spread_angle(float base, float mult, float add, bool use_add, float& out) {
  if (!std::isfinite(base)) return false;
  if (!std::isfinite(mult) || std::signbit(mult) || (mult != 0.0f && !std::isnormal(mult)) || mult > 10.0f) return false;
  if (!std::isfinite(add) || std::fabs(add) > 45.0f) return false;
  float v = base * mult + (use_add ? add : -0.0f);
  if (!std::isfinite(v) || v < 0.0f || v > 45.0f) return false;
  if (v != 0.0f && !std::isnormal(v)) return false;
  out = v; return true;
}
// Nuar sub_2586058, шаги 7-8: «оружие в покое». recoil_sq = v65²+v66² — квадрат вектора отдачи (угол отдачи × множитель точности, из sub_258332C),
// а не скорость игрока: прицел «успокоился», если отдача < 0.05 и разброс не вырос относительно покоя.
inline bool weapon_at_rest(float recoil_sq, float spread_now, float spread_rest) {
  if (recoil_sq > 0.0025f) return false;
  float tol = std::fabs(spread_rest) * 0.01f; if (tol < 0.001f) tol = 0.001f;
  return spread_now <= spread_rest + tol;
}
// Rest percentage gate (aim.*.trigger.weapon_at_rest_percent, 0..100):
// 0 disables the gate; 100 enforces strict Nuar sub_2586058 rest (recoil_sq <= 0.0025f).
inline bool weapon_at_rest_ok(float recoil_sq, float rest_percent, float min_rest_percent) {
  if (!std::isfinite(min_rest_percent) || min_rest_percent <= 0.0f) return true;
  if (!std::isfinite(recoil_sq) || !std::isfinite(rest_percent)) return false;
  if (min_rest_percent >= 99.5f && recoil_sq > 0.0025f) return false;
  return rest_percent >= min_rest_percent;
}
}
