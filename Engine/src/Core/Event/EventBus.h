#pragma once
#include "spch.h"
#include "Event.h"

namespace Six {
	// ★ 统一的事件接收接口 —— SApplication / SInput / SSystem / SProgram 都继承它。
	//   构造时自动注册进 SEventBus, 析构时自动注销(RAII), 因此总线的派发列表
	//   永远只包含活着的接收者, 不需要外部手动 Add/Remove。
	//
	//   priority 越小越先收到事件。默认值见各派生类。派发中任何接收者把事件
	//   标记成 handled, 后面的接收者就不再收到。
	class SIXAPI SEventTarget {
	public:
		virtual ~SEventTarget();
		// ★ 统一事件入口: 派生类按需重写, 用 SEventDispatcher 做类型安全分发。
		virtual void OnEvent(SEvent& e) = 0;
		int GetPriority() const { return m_priority; }
	protected:
		explicit SEventTarget(int priority);
	private:
		int m_priority;
	};
	class SIXAPI SEventBus {
	public:
		static SEventBus& Get();
		SEventBus() = default;
		~SEventBus() = default;
		SEventBus(const SEventBus&) = delete;
		SEventBus& operator=(const SEventBus&) = delete;
		void RegisterTarget(SEventTarget* target);
		void UnregisterTarget(SEventTarget* target);
		template <typename T>
		void Subscribe(std::function<void(const T&)> fn) {
			m_handlers[T::GetStaticTypeId()].push_back(
				[fn](SEvent& e) { fn(static_cast<const T&>(e)); });
		}
		template <typename T>
		void UnsubscribeAll() {
			m_handlers.erase(T::GetStaticTypeId());
		}
		void Dispatch(SEvent& e);
	private:
		std::vector<SEventTarget*> m_targets;
		std::unordered_map<size_t, std::vector<std::function<void(SEvent&)>>> m_handlers;
		std::vector<SEvent*> m_waiting;
	};
}
