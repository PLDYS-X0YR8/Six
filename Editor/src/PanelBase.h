#pragma once
#include <SixEngine.h>

namespace SixEditor {
	class SEPanel:public Six::SEventTarget {
	public:
	// ★ SEventTarget 的构造是 protected 且【必须传 priority】(构造即注册进
	//   SEventBus, 析构即注销)。它没有默认构造 -> SEPanel 不显式转发的话,
	//   自己的默认构造会被隐式删除, 所有派生面板 new XXX() 全报
	//   C2280「尝试引用已删除的函数」。
	//   priority 约定: App 100 / Input 200 / 场景 System+Program 300 / 编辑器面板 400
	//   (面板排最后 -> 先让场景把状态改完, 面板再读, 不会读到半更新状态)
	explicit SEPanel(int priority = 400) : Six::SEventTarget(priority) {}
		virtual void Render() = 0;
		virtual const char* GetTitle() = 0;
		virtual bool IsOpen() { return m_open; }
		virtual void SetOpen(bool open) { m_open = open; }
		virtual void OnEvent(Six::SEvent& e) = 0;
	protected:
		bool m_open = true;
	};
}