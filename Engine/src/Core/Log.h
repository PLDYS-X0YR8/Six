#pragma once
#include "spch.h"
#include "Timer.h"
#include "AppContext.h"
#include <string>
#include <vector>
namespace Six {
	enum class SLogLevel {
		Debug,
		Info,
		Warning,
		Error,
		Fatal
	};
	struct SLogMessage {
		SLogLevel level;
		std::string content;
		std::string category;
		std::string filename;
		std::string time;
		int line;
	};
	extern SIXAPI std::vector<SLogMessage> g_GlobalLogMessages;
	class SLogger{
	public:
		SLogLevel m_filterLevel = SLogLevel::Debug;
		bool show_filename = false;
		bool show_line = false;
		bool show_time = false;
	public:
		virtual void Clear() = 0;
		virtual void Send(SLogLevel level, const std::string& content, const std::string& category, const std::string& filename, const std::string& time, int line) = 0;
		virtual void Send(SLogMessage message) = 0;
	protected:
		// ★ 必须是 protected 而不是 private:
		//   派生类(SELogWin)的默认构造函数要调用基类构造,
		//   private 的话派生类同样调不到 -> C2280 "尝试引用已删除的函数"
		SLogger() = default;
	};

	SLogger* CreateLogger();

	// ★ 日志辅助: 统一构造 SLogMessage 并发给全局 logger。
	//   为什么不用"宏里套 lambda"的写法:
	//     那个 lambda 是无捕获的, content 一旦引用调用点的局部变量就编译不过
	//     (E1735 / C3493); 而且宏展开成 Send(...) 还隐式依赖 this, 在 lambda 里同样炸。
	//   content 要能转成 std::string —— glm::vec3 这种得调用方自己先转。
	// ★ 日志级别名(控制台输出用)
	inline const char* SLogLevelName(SLogLevel level) {
		switch (level) {
		case SLogLevel::Debug:   return "Debug";
		case SLogLevel::Info:    return "Info";
		case SLogLevel::Warning: return "Warning";
		case SLogLevel::Error:   return "Error";
		case SLogLevel::Fatal:   return "Fatal";
		}
		return "?";
	}

	inline void Log(SLogLevel level, const std::string& content, const std::string& category, const char* file, int line) {
		// ★ timer 可能还没建(引擎早期 / 静态初始化阶段) -> 判空, 别在这里崩
		const std::string ts = SGetTimer() ? SGetTimer()->GetNowTime().toStringTime() : std::string();
		g_GlobalLogMessages.push_back({ level, content, category, file, ts, line });
		// ★ 同时往控制台吐一份:
		//   引擎日志不只给 Log 面板看 —— GUI 程序的控制台(VS 的输出窗口)也该看得见。
		//   以前项目加载那一路全走 std::cout/std::cerr, Log 面板里一条都没有。
		std::cout << "[" << SLogLevelName(level) << "][" << category << "] " << content
				  << " (" << file << ":" << line << ")" << std::endl;
	}
}

// ★ 用法: SIXLOG(Six::SLogLevel::Info, "内容", "分类")
//   content 里如果有逗号, 整个表达式要用括号包起来 —— 预处理器不认字符串字面量里的逗号
#define SIXLOG(level, content, category) \
    Six::Log(level, content, category, __FILE__, __LINE__)
#define SIX_DEBUG(content, category) \
    Six::Log(Six::SLogLevel::Debug, content, category, __FILE__, __LINE__)
#define SIX_INFO(content, category) \
    Six::Log(Six::SLogLevel::Info, content, category, __FILE__, __LINE__)
#define SIX_WARNING(content, category) \
    Six::Log(Six::SLogLevel::Warning, content, category, __FILE__, __LINE__)
#define SIX_ERROR(content, category) \
    Six::Log(Six::SLogLevel::Error, content, category, __FILE__, __LINE__)
#define SIX_FATAL(content, category) \
    Six::Log(Six::SLogLevel::Fatal, content, category, __FILE__, __LINE__)
