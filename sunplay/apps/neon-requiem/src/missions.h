#pragma once
namespace nr {
enum ObjectiveKind { OB_NONE, OB_GOTO, OB_HACK, OB_CLEAR, OB_COLLECT, OB_DESTROY, OB_HOLD, OB_EXTRACT };
struct Step { unsigned char kind, where, need; const char* text; };
constexpr int kSteps = 6, kMissions = 6;
struct Mission { const char *name, *brief; int pay; Step step[kSteps]; };
extern const Mission kMission[kMissions];
}  // namespace nr
