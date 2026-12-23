#pragma once
// Shared between the mixer and preview window. These are transport leads,
// not a promise about the interval between an action and a sound in the room.
namespace BufferPresets {
constexpr int rapid=305, normal=380, steady=520;
constexpr bool valid(long ms){return ms==rapid||ms==normal||ms==steady;}
constexpr int restore(long saved){
    return valid(saved)?static_cast<int>(saved):saved==275?rapid:normal;
}
constexpr int slot(long ms){return ms==rapid?0:ms==steady?2:1;}
constexpr int at(long index){return index<=0?rapid:index>=2?steady:normal;}
constexpr int monitor(long ms){
    // Relative to the Mac's scheduled output. The middle lead is an initial
    // interpolation, not a measurement of the new mode.
    return restore(ms)+62;
}
static_assert(restore(275)==305&&restore(305)==305&&restore(380)==380&&restore(520)==520);
static_assert(restore(0)==380&&restore(-1)==380&&restore(65535)==380&&!valid(275));
static_assert(at(slot(rapid))==rapid&&at(slot(normal))==normal&&at(slot(steady))==steady);
static_assert(monitor(275)==367&&monitor(305)==367&&monitor(380)==442&&monitor(520)==582);
}
