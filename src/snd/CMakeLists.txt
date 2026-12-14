# The game's sound driver, reimplemented natively (docs/decisions/0003-sound-driver.md). No dependencies: it works
# on a sound RAM image the caller owns.
add_library(spe_snd STATIC driver.cpp music.cpp sequencer.cpp engine.cpp scsp.cpp effects.cpp dsp.cpp titan.cpp titan_voice.cpp titan_seq.cpp titan_ctrl.cpp titan_control.cpp)
spe_target(spe_snd)
