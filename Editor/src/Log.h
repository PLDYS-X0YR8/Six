#pragma once
#include <iostream>
#include <string>
#include <vector>
#include <imgui.h>
#include <imgui_stdlib.h>
#include "PanelBase.h"
#include "SixEngine.h"
namespace SixEditor {
	class SELogWin :public SEPanel,public Six::SLogger{
	public:
		// ★ 不用单例 —— 实例由宿主创建(见 main.cpp 的 Six::CreateLogger),
		//   Editor 再把【同一个实例】同时当成 ImGui 面板和 Engine 的全局 logger
		SELogWin() = default;
	public:

		virtual bool IsImportant() override {return false;}
		void Render() override;
		const char* GetTitle() override { return "Log"; }
		void Clear() override;
		void Send(Six::SLogLevel level, const std::string& content, const std::string& category, const std::string& filename,const std::string& time, int line) override;
		void Send(Six::SLogMessage message) override;
		void OnInit() override;
		void OnEvent(Six::SEvent& e) override {};
	};
}

/**/