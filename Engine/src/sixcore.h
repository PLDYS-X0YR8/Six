#pragma once
#include "Core/PlatformDetection.h"
#ifdef SIX_WINDOWS
	#ifdef SIX_EXPORT
		#define SIXAPI __declspec(dllexport)
	#elif defined(SIX_STATIC)
		#define SIXAPI
	#else
		#define SIXAPI __declspec(dllimport)
	#endif
#elif defined(SIX_LINUX)
	#ifdef SIX_EXPORT
		#define SIXAPI __attribute__((visibility("default")))
	#elif defined(SIX_STATIC)
		#define SIXAPI
	#else
		#define SIXAPI __attribute__((visibility("default")))
	#endif
#else
	#error "We don't support this platform exporter" 
#endif