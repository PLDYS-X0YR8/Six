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
		std::string SIXAPI FileDialog(const std::string& title, const std::string& filter);
		std::string SIXAPI FileDialog(const std::wstring& title, const std::wstring& filter);
		std::string SIXAPI FileDialog(const char* title, const char* filter);
		std::string SIXAPI FileDialog(const wchar_t* title, const wchar_t* filter);
	}
}