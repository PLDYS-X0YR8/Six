#include "spch.h"
#include "AppContext.h"
#include "Application.h"
#include "Timer.h"
#include "Log.h"

#include "Project/Project.h"      // ★ 只有这一个 TU 会编 json.hpp
#include "Assets/FileSystem.h"    // SGetProjectFile()

namespace Six {
	// 匿名 namespace:存储只存在于 Engine.dll 内部,外部只能走 SAppContext 的导出函数
	namespace {
		SApplication* s_app = nullptr;
		STimer* s_timer = nullptr;
		SLogger* s_logger = nullptr;
		std::unique_ptr<SProject> s_project;   // 项目配置: 引擎内单副本
		bool s_projectTried = false;            // 只尝试发现一次, 免得每次访问都刷屏
	}

	SApplication* SAppContext::App() {
		return s_app;
	}
	void SAppContext::SetApp(SApplication* app) {
		s_app = app;
	}
	STimer* SAppContext::Timer() {
		return s_timer;
	}
	void SAppContext::SetTimer(STimer* timer) {
		s_timer = timer;
	}
	SLogger* SAppContext::Logger() {
		return s_logger;
	}
	void SAppContext::SetLogger(SLogger* logger) {
		s_logger = logger;
	}
	SProject* SAppContext::Project() {
		if (!s_projectTried) {
			s_projectTried = true;
			const auto file = SGetProjectFile();
			if (file.ToString().empty()) {
				std::cerr << "*.sixproj.json not found" << std::endl;
			} else {
					// ★ 找不到文件也给一个空项目: 调用方不必到处判空, 用 IsLoaded() 区分
					s_project = std::make_unique<SProject>(file.ToString().empty() ? SPath() : file);
			}
		}
		return s_project.get();
	}
	bool SAppContext::LoadProject(const SPath& file) {
		// ★ 先切项目根, 再加载:
		//   SProjSetting::Load 里的 "Config Path" / "Scene Path" / "Assets Path"
		//   全是【相对项目根】解析的, 根不对 -> conf / scenes / assets 一个都找不到。
		const auto oldRoot = SGetProjectRoot();
		const bool hadOverride = SHasProjectRootOverride();
		const auto newRoot = file.ToPath().parent_path();
		if (!newRoot.empty()) {
			SSetProjectRoot(newRoot);
			SIX_INFO(SFORMAT("项目根切换到: {}", SPathToUtf8(newRoot)), "Project");
		}

		auto proj = std::make_unique<SProject>(file);
		if (!proj->IsLoaded()) {
			// 加载失败 -> 把项目根还原回去, 别把引擎指到一个读不了的项目上
			if (hadOverride) SSetProjectRoot(oldRoot);
			else SSetProjectRoot(std::filesystem::path());
			return false;
		}
		SIX_INFO(SFORMAT("项目加载成功: {} (Entry Point: {})", proj->GetName(), proj->GetEntryPoint()), "Project");
		s_project = std::move(proj);
		s_projectTried = true;
		return true;
	}
	void SAppContext::Reset() {
		s_app = nullptr;
		s_timer = nullptr;
		s_logger = nullptr;
		s_project.reset();
		s_projectTried = false;
		// ★ 项目根覆盖也一起清掉 -> 回到"按 exe 目录自动发现"的初始状态
		SSetProjectRoot(std::filesystem::path());
	}
}
