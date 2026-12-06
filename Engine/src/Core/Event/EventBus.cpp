#include "spch.h"
#include "EventBus.h"
#include "../Application.h"
#include "../AppContext.h"
#include <algorithm>

namespace Six {
	SEventBus& SEventBus::Get() {
		// ★ 存在 Engine.dll 里只有一份(函数内 static), 跨 DLL 共享同一个总线。
		static SEventBus bus;
		return bus;
	}

	// ===== SEventTarget: 构造即注册, 析构即注销 =====
	SEventTarget::SEventTarget(int priority) : m_priority(priority) {
		SEventBus::Get().RegisterTarget(this);
	}
	SEventTarget::~SEventTarget() {
		SEventBus::Get().UnregisterTarget(this);
	}

	void SEventBus::RegisterTarget(SEventTarget* target) {
		if (!target) return;
		auto& v = m_targets;
		// 去重: 同一个对象不重复注册
		if (std::find(v.begin(), v.end(), target) != v.end()) return;
		// 按 priority 升序插入(稳定: 同优先级保持注册先后)。
		auto pos = std::upper_bound(v.begin(), v.end(), target->GetPriority(),
			[](int prio, SEventTarget* t) { return prio < t->GetPriority(); });
		v.insert(pos, target);
	}

	void SEventBus::UnregisterTarget(SEventTarget* target) {
		if (!target) return;
		auto& v = m_targets;
		v.erase(std::remove(v.begin(), v.end(), target), v.end());
	}

	void SEventBus::Dispatch(SEvent& e) {
		if (e.is<SSignalEvent>() && !SGetApp()->IsInit()) {
			m_waiting.push_back(&e);
		}
		if(!m_waiting.empty()){
			for (size_t i = 0; i < m_waiting.size(); i++)
			{
				auto it = m_handlers.find(m_waiting[i]->GetTypeId());
				if (it != m_handlers.end()) {
					for (auto& fn : it->second) {
						fn(*m_waiting[i]);
						if (m_waiting[i]->IsHandled()) return;
					}
				}
				std::vector<SEventTarget*> snapshot = m_targets;
				for (auto* target : snapshot) {
					if (!target) continue;
					target->OnEvent(*m_waiting[i]);
					if (m_waiting[i]->IsHandled()) return;
				}
			}
			m_waiting.clear();
		}
		auto it = m_handlers.find(e.GetTypeId());
		if (it != m_handlers.end()) {
			for (auto& fn : it->second) {
				fn(e);
				if (e.IsHandled()) return;
			}
		}
		// ②③④ 按 priority 顺序派发给所有注册 target。
		//   拷贝一份快照: 接收者可能在 OnEvent 里注销自己/别的 target,
		//   直接遍历 m_targets 会导致迭代器失效。
		std::vector<SEventTarget*> snapshot = m_targets;
		for (auto* target : snapshot) {
			if (!target) continue;
			target->OnEvent(e);
			if (e.IsHandled()) return;
		}
	}
}
