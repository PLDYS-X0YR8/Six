#include "spch.h"

namespace Six {
	namespace SUtils {
		void SIXAPI BeepSound(int HZ,int time) {
#ifdef _WIN32


			std::thread task{ [HZ,time]() {
				Beep(HZ,time);
				} };
			task.detach();
#endif
		}
	}
}