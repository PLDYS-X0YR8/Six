#pragma once
#include "spch.h"
#include "Core/Defines/AllDefines.h"

namespace Six {
	// ★ FNV-1a hash —— 事件类型 id 用它, 不用自增计数器。
	//   计数器(m_nextid++)跨 DLL 不一致: Engine.dll 和 Editor.exe 各数各的,
	//   结果是 Editor 里 is<SCollideEvent>() 永远 false。
	//   typeid(T).name() 在同一编译器下跨模块/跨 DLL 完全一致 -> hash 也就一致。
	//   (和 SComponent 的 HashTypeName 同一个思路)
	inline size_t SEventHashTypeName(const char* s) {
		constexpr size_t FNV_OFFSET = 14695981039346656037ULL;
		constexpr size_t FNV_PRIME = 1099511628211ULL;
		size_t h = FNV_OFFSET;
		while (*s) {
			h ^= static_cast<size_t>(*s++);
			h *= FNV_PRIME;
		}
		return h;
	}
}

#define SIX_EVENT(cc) \
	public: \
		static size_t GetStaticTypeId() { \
			return StaticTypeId<cc>(); \
		} \
		static size_t GetStaticType() { \
			return StaticTypeId<cc>(); \
		} \
		virtual size_t GetTypeId() const override { return GetStaticTypeId(); } \
		virtual size_t GetEventType() const override { return GetStaticTypeId(); }
namespace Six{
	class SIXAPI SEvent {
	public:
		virtual ~SEvent() = default;
		virtual size_t GetTypeId() const = 0;
		// ★ 事件类型标识(和 GetTypeId 同一个值, 两个名字都留着方便用)
		virtual size_t GetEventType() const { return GetTypeId(); }
		template <typename T>
		static size_t StaticTypeId() {
			static const size_t id = SEventHashTypeName(typeid(T).name());
			return id;
		}

		virtual std::string toString() const = 0;
		template <typename T>
		bool is() const { return GetTypeId() == T::GetStaticTypeId(); }
		void SetSourceWindow(void* w) { m_sourceWindow = w; }
		void* GetSourceWindow() const { return m_sourceWindow; }

		// ★ handled 标志: 任何接收者都可以把事件标记成"已处理",
		//   派发器看到它就停 —— 相当于 DOM 的 stopPropagation。
		bool IsHandled() const { return m_handled; }
		void SetHandled(bool handled) { m_handled = handled; }
	protected:
		void* m_sourceWindow = nullptr;
		bool m_handled = false;
	};
	// ★ 类型安全的分发器: 拿一个事件, 试着用 T 类型的处理函数接它。
	//   用法:
	//     void MyProgram::OnEvent(SEvent& e) {
	//         SEventDispatcher d(e);
	//         d.Dispatch<SCollideEvent>([](SCollideEvent& ev) {
	//             ...; return true;   // 返回值写进 handled
	//         });
	//     }
	class SEventDispatcher {
		template<typename T>
		using EventFn = std::function<bool(T&)>;
	public:
		SEventDispatcher(SEvent& event)
			: m_Event(event) {
		}

		template<typename T>
		bool Dispatch(EventFn<T> func) {
			if (m_Event.GetEventType() == T::GetStaticType())
			{
				m_Event.SetHandled(func(static_cast<T&>(m_Event)));
				return true;
			}
			return false;
		}
		bool IsHandled() const { return m_Event.IsHandled(); }
	private:
		SEvent& m_Event;
	};
	class SIXAPI SWinClosedEvent : public SEvent {
		SIX_EVENT(SWinClosedEvent)
	public:
		std::string toString() const override { return "Window Closed"; }
	};

	class SIXAPI SWinResizedEvent : public SEvent {
		SIX_EVENT(SWinResizedEvent)
	public:
		SWinResizedEvent(uint32_t width, uint32_t height) :m_width(width), m_height(height){}
		inline uint32_t GetWidth() const { return m_width; }
		inline uint32_t GetHeight() const { return m_height; }
		std::string toString() const override {
			std::stringstream ss;
			ss << "Window Resized:" << m_width << "*" << m_height;
			return ss.str();
		}
	private:
		uint32_t m_width;
		uint32_t m_height;
	};
	class SIXAPI SKeyPressedEvent : public SEvent {
		SIX_EVENT(SKeyPressedEvent)
	public:
		SKeyPressedEvent(SKeyCodes key,int repeat):m_key(key),m_repeat(repeat){}
		inline SKeyCodes GetKeyCode() const { return m_key; }
		inline int GetRepeat() const { return m_repeat; }
		std::string toString() const override {
			std::stringstream ss;
			ss << "Key Pressed: " << S_Key2Str(m_key) << "(" << m_repeat << ")";
			return ss.str();
		}
	private:
		SKeyCodes m_key;
		int m_repeat;
	};

	class SIXAPI SKeyReleasedEvent : public SEvent {
		SIX_EVENT(SKeyReleasedEvent)
	public:
		SKeyReleasedEvent(SKeyCodes key) :m_key(key){}
		inline SKeyCodes GetKeyCode() const { return m_key; }
		std::string toString() const override {
			std::stringstream ss;
			ss << "Key Released: " << S_Key2Str(m_key);
			return ss.str();
		}
	private:
		SKeyCodes m_key;
	};

	class SIXAPI SKeyTypedEvent : public SEvent {
		SIX_EVENT(SKeyTypedEvent)
	public:
		SKeyTypedEvent(uint32_t key) :m_codepoint(key) {}
		inline char GetCharCode() const { return (char)m_codepoint; }
		inline uint32_t GetCode() const { return m_codepoint; }
		std::string toString() const override {
			std::stringstream ss;
			ss << "Key Typed: " << (char)m_codepoint;
			return ss.str();
		}
	private:
		uint32_t m_codepoint;
	};
	class SIXAPI SMouseButtonPressedEvent : public SEvent {
		SIX_EVENT(SMouseButtonPressedEvent)
	public:
		SMouseButtonPressedEvent(SMouseButton mb,int repeat):m_button(mb),m_repeat(repeat){}
		inline SMouseButton GetMouseButton() const { return m_button; }
		inline int GetRepeat() const { return m_repeat; }
		std::string toString() const override {
			std::stringstream ss;
			ss << "Mouse Pressed: " << S_MouseButton2Str(m_button)<<"("<<m_repeat<<")";
			return ss.str();
		}
	private:
		SMouseButton m_button;
		int m_repeat;
	};

	class SIXAPI SMouseButtonReleasedEvent : public SEvent {
		SIX_EVENT(SMouseButtonReleasedEvent)
	public:
		SMouseButtonReleasedEvent(SMouseButton mb) :m_button(mb) {}
		inline SMouseButton GetMouseButton() const { return m_button; }
		std::string toString() const override {
			std::stringstream ss;
			ss << "Mouse Released: " << S_MouseButton2Str(m_button);
			return ss.str();
		}
	private:
		SMouseButton m_button;
	};

	class SIXAPI SMouseMovedEvent : public SEvent {
		SIX_EVENT(SMouseMovedEvent)
	public:
		SMouseMovedEvent(int X,int Y):m_x(X),m_y(Y){}
		inline int GetX() const { return m_x; }
		inline int GetY() const { return m_y; }
		std::string toString() const override {
			std::stringstream ss;
			ss << "Mouse Moved:" << m_x << "," << m_y;
			return ss.str();
		}
	private:
		int m_x;
		int m_y;
	};

	class SIXAPI SMouseScrolledEvent : public SEvent {
		SIX_EVENT(SMouseScrolledEvent)
	public:SMouseScrolledEvent(double X, double Y) :m_ox(X), m_oy(Y) {}
		inline double GetX() const { return m_ox; }
		inline double GetY() const { return m_oy; }
		std::string toString() const override {
			std::stringstream ss;
			ss << "Mouse Scrolled:" << m_ox << "," << m_oy;
			return ss.str();
		}
	private:
		double m_ox;
		double m_oy;
	};
	class SIXAPI SStringInfoEvent : public SEvent { //适合单纯传送字符串
		SIX_EVENT(SStringInfoEvent)
	public:
		SStringInfoEvent(const std::string& info) : m_info(info) {}
		std::string toString() const override {
			return std::format("String Info: {}", m_info);
		}
		std::string GetInfo() const { return m_info; }
		std::string GetInfo() { return m_info; }
	private:
		std::string m_info;
	};
	template <typename T>
	class SStructInfoEvent : public SEvent { //适合发送结构化数据
		SIX_EVENT(SStructInfoEvent<T>)
	public:
		SStructInfoEvent(const T& info) : m_info(info) {}

		std::string toString() const override {
			return "Struct Info Event (Type: " + std::string(typeid(T).name()) + ")";
		}
		const T& GetInfo() const { return m_info; }
		T& GetInfo() { return m_info; }

	private:
		T m_info;
	};
	class SIXAPI SSignalEvent : public SEvent { //适合通知某系统,发送信号
		SIX_EVENT(SSignalEvent)
	public:
		SSignalEvent(int info,void* sender) : data(info), from(sender) {}
		std::string toString() const override {
			return std::format("Signal Info");
		}
		int GetInfo() const { return data; }
		int GetInfo() { return data; }
		template <typename T>
		T* GetSender() { return (T*)from; }
		void* GetSender() { return from; }
	private:
		int data;
		void* from = nullptr;
	};
}

