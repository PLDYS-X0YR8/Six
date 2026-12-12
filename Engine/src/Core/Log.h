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
	inline void Log(SLogLevel level, const std::string& content, const std::string& category, const char* file, int line) {
		g_GlobalLogMessages.push_back({ level, content, category, file,SGetTimer()->GetNowTime().toStringTime(), line});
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
