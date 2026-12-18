Adding a new effect to OpenMixerControl needs some manual work in the GUI at the moment. Here are the important steps to add a new FX-plugin to the UI

enum.h
======================================
- add new FX_PARAMETER_... to MP_CAT
- add new FX_..._... to MP_ID
- add new effect to FX_TYPE

fxmath.cpp / fxmath.h
======================================
- add fxCalcParameters_...(...) function to FxMath-class

page-effects.h
======================================
- add FX_PARAMETER_... to filter_cat_fx

mixer.cpp
======================================
- add FX_PARAMETER_... to filter_cat

mixerparameter.cpp
======================================
- add FX_TYPE

mixerparameter.h
======================================
- add FX_PARAMETER_... to function BelongsToFX()

config.cpp
======================================
- add individual configuration for each mixerparameter to function DefineMixerparameters()
- add push_back-function to function DefineFxParameters()

dsp1.cpp
======================================
- add transmit-function to function DSP2_SendFxParameter()