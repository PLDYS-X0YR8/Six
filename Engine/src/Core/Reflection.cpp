#include "spch.h"
#include "Reflection.h"

namespace Six {
	SIXAPI SReflectionRegistry& SGetRR() {
		static SReflectionRegistry instance;
		return instance;
	}
}