#pragma once
#include "Event.h"
#include "spch.h"

namespace Six {
    constexpr uint32_t SSIG_Invalid = UINT32_MAX;
    constexpr uint32_t SSIG_AudioPlayOnce = 0;
    constexpr uint32_t SSIG_AudioStop = 1;
    constexpr uint32_t SSIG_AudioPause = 2;
    constexpr uint32_t SSIG_AudioStart = 3;
    constexpr uint32_t SSIG_ColliderAdded = 4;
    constexpr uint32_t SSIG_RenderSystemAdded = 5;
    constexpr uint32_t SSIG_RenderSystemRemoved = 6;

    // 2. 信号注册表单例
    class SIXAPI SSignalRegistry {
    public:
        static SSignalRegistry& Get();

        // 供业务层（Sandbox / Editor）注册自定义信号
        // 返回分配的唯一 ID
        uint32_t RegisterCustom(const std::string& name);

        // 供调试/日志使用：把 ID 转回人类可读的名字
        std::string GetName(uint32_t id) const;

    private:
        SSignalRegistry() = default; // 单例私有构造

        // 记录当前分配到的最大 ID（内置占用了 0-6，所以从 7 开始）
        uint32_t m_nextCustomId = 7;

        std::unordered_map<uint32_t, std::string> m_names;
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
    class SIXAPI SSignalEvent : public SEvent {
        SIX_EVENT(SSignalEvent)

    public:
        SSignalEvent(uint32_t info, void* sender) : m_info(info), m_sender(sender) {}

        // ★ 完美闭环：通过注册表把冷冰冰的数字翻译成人类可读的名字
        std::string toString() const override {
            return "Signal Event: " + SSignalRegistry::Get().GetName(m_info);
        }

        uint32_t GetInfo() const { return m_info; }

        // 安全地把 void* 转回你需要的类型（比如 SEntity* 或 SAudioRes*）
        template <typename T>
        T* GetSender() const { return static_cast<T*>(m_sender); }

        void* GetSender() const { return m_sender; }

    private:
        uint32_t m_info;
        void* m_sender = nullptr;
    };
}