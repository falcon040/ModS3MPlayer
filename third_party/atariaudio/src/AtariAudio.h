//----------------------------------------------------------
//
//	AtariAudio 1.31
//	Small & accurate ATARI-ST audio emulation
//	by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//
//----------------------------------------------------------
#pragma once

#define	ATARI_AUDIO_VERSION		"1.31"

#include "SndhRenderer.h"
#if defined(ATARIAUDIO_ENABLE_YM) && ATARIAUDIO_ENABLE_YM
#include "YmRenderer.h"
#endif
