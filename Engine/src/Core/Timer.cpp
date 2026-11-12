#include "spch.h"
#include "Timer.h"

namespace Six {
	bool STimer::Init() {
		m_start = std::chrono::steady_clock::now();
		deltatime = 0.0f;
		nowtime = 0.0f;
		lasttime = 0.0f;
		m_firstFrame = true;
		m_counter = 0;
		return true;
	}

	void STimer::Update() {
		auto current = std::chrono::steady_clock::now();
		nowtime = std::chrono::duration<float>(current - m_start).count();
		// ★ deltatime = 相邻两帧【开始时刻】的间隔 = 真实帧耗时。
		//
		//   原来是在 sleep 之后才做差, 算出来的是"睡了多久"而不是"一帧多久":
		//     - m_setfps=60 时 deltatime 恒等于 sleep 时长 -> FPS 恒报 ~60,
		//       哪怕这一帧实际跑了 30ms(真实 FPS 33)也看不出来
		//     - m_setfps>=1000 时 1000/(int)m_setfps==0 -> sleep(0),
		//       差值只剩两次取时钟的 ~1us -> FPS 报 60 万; 偶尔 <=1us 就报 0
		if (m_firstFrame) {
			deltatime = 0.f;      // 第一帧没有"上一帧"可比
			m_firstFrame = false;
		}
		else {
			deltatime = nowtime - lasttime;
		}

		// 上一帧真正干活的时间 = 上一帧总耗时 - 上一帧睡掉的时间
		const float workTime = deltatime - m_lastSleep;
		lasttime = nowtime;

		if (m_setfps > 0.f) {
			// 帧率上限: 只补足这一帧【剩下的空闲时间】, 而不是无条件睡满一整帧。
			//
			//   后者会让帧周期 = 睡眠 + 干活 = 白白多睡一个 target:
			//     干活 17ms + 睡 16.7ms = 33.7ms -> 明明能干到 59 FPS 却只有 29。
			//   填空闲才是上限该有的语义: 干活比 target 短就补足, 比 target 长就一帧都不睡。
			const float target = 1.0f / m_setfps;
			const float sleepSec = target - (workTime > 0.f ? workTime : 0.f);
			if (sleepSec > 0.f) {
				const auto sleepStart = std::chrono::steady_clock::now();
				std::this_thread::sleep_for(
					std::chrono::duration_cast<std::chrono::steady_clock::duration>(
						std::chrono::duration<float>(sleepSec)));
				// 记【实际】睡了多少: Windows 定时器精度 15.6ms, 请求值 != 实际值
				m_lastSleep = std::chrono::duration<float>(
					std::chrono::steady_clock::now() - sleepStart).count();
			}
			else {
				m_lastSleep = 0.f;
			}
		}
		else {
			m_lastSleep = 0.f;
		}

		if (deltatime > 1e-6f) m_fps = 1.f / deltatime;
		else m_fps = 0.f;
	}

	void STimer::Reset() {
		m_start = std::chrono::steady_clock::now();
		deltatime = 0.0f;
		nowtime = 0.0f;
		lasttime = 0.0f;      // ★ 原来没重置: Reset 后第一次 Update 的差值会算成负数
		m_firstFrame = true;
		m_counter = 0;
	}

	STimeParts STimer::GetNowTime() {
		STimeParts time_parts;
		auto now = std::chrono::system_clock::now();
		std::time_t t = std::chrono::system_clock::to_time_t(now);
		std::tm tm_buf{};
#ifdef SIX_WINDOWS
		localtime_s(&tm_buf, &t);
#else
		localtime_r(&t, &tm_buf);
#endif
		time_parts.year = tm_buf.tm_year + 1900;
		time_parts.month = tm_buf.tm_mon+1;
		time_parts.day = tm_buf.tm_mday;
		time_parts.hour = tm_buf.tm_hour;
		time_parts.minute = tm_buf.tm_min;
		time_parts.second = tm_buf.tm_sec;
		time_parts.millisecond = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
		time_parts.weekday = tm_buf.tm_wday;
		time_parts.yearday = tm_buf.tm_yday;
		time_parts.isdst = tm_buf.tm_isdst;
		return time_parts;
	}
	int64_t STimer::GetTime()
	{
		auto now = std::chrono::system_clock::now();
		// 转换为自 1970-01-01 以来的毫秒数
		auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
			now.time_since_epoch()
		).count();
		return ms;
	}
}