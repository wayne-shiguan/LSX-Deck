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
// The transport can change its lead in place. Never cross the tested envelope.
constexpr int step=5, sweep=75;
constexpr bool allowed(long ms){return ms>=rapid&&ms<=steady&&ms%step==0;}
constexpr int lower(long preset){return preset-rapid<sweep?rapid-static_cast<int>(preset):-sweep;}
constexpr int upper(long preset){return steady-preset<sweep?steady-static_cast<int>(preset):sweep;}
constexpr int fine(long preset,long offset){
    if(!valid(preset))return 0;
    auto c=offset<lower(preset)?lower(preset):offset>upper(preset)?upper(preset):static_cast<int>(offset);
    return ((c+(c>=0?step/2:-step/2))/step)*step;
}
constexpr int effective(long preset,long offset){return restore(preset)+fine(restore(preset),offset);}
static_assert(effective(305,-40)==305&&effective(520,40)==520&&effective(380,-40)==340&&effective(380,40)==420);
static_assert(fine(380,2)==0&&fine(380,-3)==-5&&fine(380,76)==75);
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
