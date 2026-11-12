#pragma once
#include <string>
#include <ctime>
#include <chrono>
#include "spch.h"
namespace Six{
	struct STimeParts {
		int year;
		int month;
		int day;
		int hour;
		int minute;
		int second;
		int millisecond;
		int weekday;
		int yearday;
		int isdst;
		std::string toStringTime(const char* format = "%H:%M:%S") {
			std::tm tm_buf{};
			tm_buf.tm_year = year - 1900;
			tm_buf.tm_mon = month - 1;
			tm_buf.tm_mday = day;
			tm_buf.tm_hour = hour;
			tm_buf.tm_min = minute;
			tm_buf.tm_sec = second;
			tm_buf.tm_isdst = isdst;
			tm_buf.tm_wday = weekday;
			tm_buf.tm_yday = yearday;
			char buffer[256];
			std::strftime(buffer, sizeof(buffer), format, &tm_buf);
			return std::string(buffer);
		}
	};
	class SIXAPI STimer
	{
	public:
		void Update();
		bool Init();
		void Reset();
		void ResetCounter() {
			m_counter = 0;
		};
		int GetCounter() const {
			return m_counter;
		};
		float GetFPS() const {
			return m_fps;
		};
		void SetFPS(float fps) {
			m_setfps = fps;
		};
		static STimeParts GetNowTime();
		static int64_t GetTime(); //时间戳
	public:
		float deltatime = 0.1f;
		float nowtime = 0.f;
	private:
		float lasttime = 0.f;
		int m_counter = 0;
		// 帧率上限(睡眠限速器)。默认 0 = 关闭。
		//   ★ 为什么默认关: 引擎已经有 vsync(glfwSwapInterval, 见 SWindow::SetVsync),
		//     帧节奏本来就由显示器刷新率决定。再叠一个 sleep 限速器就是双重限速:
		//     vsync 等 16.7ms + sleep 再睡 16ms + 干活 -> 帧率直接腰斩到 30。
		//   想要一个跟 vsync 无关的硬上限时再 SetFPS(30) 之类的。
		float m_setfps = 0;
		float m_fps = 60;
		// 第一帧没有"上一帧"可比, 差值直接给 0(否则会拿 OnInit 的耗时当帧耗时)
		bool m_firstFrame = true;
		// 上一帧实际睡掉的时长(用于把帧周期里的"空闲"和"干活"分开)
		float m_lastSleep = 0.f;
		std::chrono::steady_clock::time_point m_start;
	};

	STimer* CreateTimer();
}

