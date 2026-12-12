#include "spch.h"
#include "EventBus.h"
#include "../Application.h"
#include "../AppContext.h"
#include "Core/Event/Signal.h"
#include "Core/Reflection.h"
#include <algorithm>

namespace Six {
	SEventBus& SEventBus::Get() {
		// ★ 故意泄漏(不销毁): 全局总线是进程级单例, 而 SEventTarget 的析构会
		//   调 SEventBus::Get().UnregisterTarget(this) —— 如果总线比那些静态
		//   对象先析构(静态析构顺序不确定), 退出时就会访问已析构的对象 -> 崩。
		//   new 出来永不 delete 就没这个问题(进程退出时由 OS 回收)。
		// ★ 存在 Engine.dll 里只有一份(函数内 static), 跨 DLL 共享同一个总线。
		static SEventBus* bus = new SEventBus();
		return *bus;
	}

	// ===== SEventTarget: 构造即注册, 析构即注销 =====
	size_t SEventTarget::s_createdTargetCount = 0;
	SEventTarget::SEventTarget(int priority) : m_priority(priority) {
		++s_createdTargetCount;
		// ★ 反射探针实例(static const ClassName _probe{})不是真的事件接收者:
		//   它只是被 SIX_REGISTER_PROPERTY 造出来算属性偏移的。
		//   注册进总线 -> 它会收到所有事件, 而它的 m_owner 是 nullptr
		//   -> 哪个 OnEvent 没判空 owner 就直接空指针解引用。
		if (Six::g_buildingReflectionProbe) return;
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

	// ★ App 是否已经初始化完(没初始化完的话还没有真正的接收者)
	static bool AppReady() {
		auto* app = SGetApp();
		return app && app->IsInit();
	}
	// 事件由【调用方】持有(绝大多数调用点传栈对象):
	//   总线不接管所有权 -> 绝不能把 &e 存进等待队列(Dispatch 返回后调用方的栈帧就没了,
	//   队列里会是悬垂指针), 也不能 delete 它(会 free 掉栈对象)。
	//   这一路直接派发, 不排队。
	void SEventBus::Dispatch(SEvent& e) {
		DispatchNow(e);
	}
	// 总线接管所有权(unique_ptr): 可以安全地延迟派发。
	void SEventBus::Dispatch(std::unique_ptr<SEvent> e) {
		if (!e) return;
		if (!AppReady()) {
			// ★ App 还没初始化完 -> 排队, 等初始化好之后回放。
			//   队列自己拥有事件(unique_ptr) -> 不会悬垂, 也不会重复释放。
			m_waiting.push_back(std::move(e));
			return;                 // ★ 本次不派发
		}
		DispatchNow(*e);
	}
	// 主动回放等待队列。
	void SEventBus::FlushWaiting() {
		if (m_waiting.empty()) return;
		auto pending = std::move(m_waiting);
		m_waiting.clear();
		for (auto& ev : pending) {
			// ★ 每个事件只在这里派发一次; unique_ptr 析构时释放一次
			DispatchNow(*ev);
		}
	}
	// 真正派发: 先回放等待队列, 再派当前事件。
	void SEventBus::DispatchNow(SEvent& e) {
		// ① 回放等待队列(App 初始化完之后才有接收者)
		if (AppReady()) FlushWaiting();
		// ② Subscribe 注册的 handler
		auto it = m_handlers.find(e.GetTypeId());
		if (it != m_handlers.end()) {
			for (auto& fn : it->second) {
				fn(e);
				if (e.IsHandled()) return;
			}
		}
		// ③ 按 priority 顺序派发给所有注册 target。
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
