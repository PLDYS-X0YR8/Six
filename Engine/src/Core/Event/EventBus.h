#pragma once
#include "spch.h"
#include "Event.h"
#include <memory>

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
		// ★ 调试用: 历史上构造过的 SEventTarget 总数
		//   (含被跳过的反射探针实例 -> 跟 GetTargetCount() 的差值就是它们)
		static size_t GetCreatedTargetCount() { return s_createdTargetCount; }
	protected:
		explicit SEventTarget(int priority);
	private:
		int m_priority;
		static size_t s_createdTargetCount;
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
		// ★ 两个重载, 区别只在【谁持有事件】:
		//   Dispatch(SEvent&):  事件由调用方持有(绝大多数调用点传栈对象),
		//                      总线【不接管所有权】-> 绝不能存它的指针, 更不能 delete。
		//   Dispatch(unique_ptr): 总线接管所有权 -> 可以安全地延迟派发(等待队列)。
		void Dispatch(SEvent& e);
		// ★ 调试用: 当前注册在总线里的接收者数量
		size_t GetTargetCount() const { return m_targets.size(); }
		void Dispatch(std::unique_ptr<SEvent> e);
		// ★ 主动回放等待队列。队列里的事件是"App 还没初始化完时"攒下的,
		//   正常会在下一次 Dispatch 时自动回放; 但如果之后一直没事件发生,
		//   队列就一直卡着 -> 需要一个显式入口(如 App 初始化完成时)。
		void FlushWaiting();
	private:
		std::vector<SEventTarget*> m_targets;
		std::unordered_map<size_t, std::vector<std::function<void(SEvent&)>>> m_handlers;
		// ★ 队列自己拥有事件(unique_ptr): 不会指向已销毁的栈对象, 释放一次且仅一次
		std::vector<std::unique_ptr<SEvent>> m_waiting;
		void DispatchNow(SEvent& e);
	};
}
