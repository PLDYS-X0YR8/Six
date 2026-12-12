#include "spch.h"
#include "Signal.h"

namespace Six {
    SSignalRegistry& SSignalRegistry::Get() {
        static SSignalRegistry instance;
        return instance;
    }

    static bool InitBuiltinSignals() {
        auto& reg = SSignalRegistry::Get();
        return true;
    }

    uint32_t SSignalRegistry::RegisterCustom(const std::string& name) {
        // 如果你怕重复注册（比如同一个游戏模块被初始化两次），可以先查一下
        for (const auto& kv : m_names) {
            if (kv.second == name) {
                return kv.first; // 已经注册过了，直接返回旧 ID
            }
        }

        uint32_t id = m_nextCustomId++;
        m_names[id] = name;
        return id;
    }

    std::string SSignalRegistry::GetName(uint32_t id) const {
        // 如果是基础信号，直接返回
        switch (id) {
        case SSIG_Invalid: return "Invalid";
        case SSIG_AudioPlayOnce: return "Audio Play Once";
        case SSIG_AudioStop: return "Audio Stop";
        case SSIG_AudioPause: return "Audio Pause";
        case SSIG_AudioStart: return "Audio Start";
        case SSIG_ColliderAdded: return "Collider Added";
        case SSIG_RenderSystemAdded: return "Render System Added";
        case SSIG_RenderSystemRemoved: return "Render System Removed";
        default: break;
        }

        // 自定义信号去 map 里找
        auto it = m_names.find(id);
        return it != m_names.end() ? it->second : "Unknown(" + std::to_string(id) + ")";
    }
}