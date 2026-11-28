#pragma once
#include "spch.h"

namespace Six {
	namespace SUtils {
		template <typename T>
		T RandomAt(T min, T max) {
			std::random_device rd{};
			std::mt19937 gen{ rd() };
			std::uniform_real_distribution<T> dist(min, max);
			return dist(gen);
		}

		void SIXAPI BeepSound(int HZ,int time=500);
	}
}