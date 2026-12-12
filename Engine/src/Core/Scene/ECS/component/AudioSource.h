#pragma once
#include "sixcore.h"
#include "../../Component.h"
#include "Core/Assets/AssetsManager.h"
#include "Core/Audio/AudioManager.h"
#include "../../../Event/EventBus.h"
#include "../../../Event/Event.h"
#include "../../../Event/Signal.h"

namespace Six {
	class SIXAPI SAudioSource : public SComponent,public SDirtyBase{
		SIX_COMPONENT(SAudioSource)
	public:
		SAssetsHandle source;
		float volume = 1.0f;
		bool is_loop = false;
		bool is_imme = false;
	public:
		SAudioSource(const std::string& audioPath) {
			source = SAssetsManager::GetInstance().LoadAsset(audioPath);
		}
		SAudioSource() = default;
		void PlayOnce() {
			SSignalEvent event{ SSIG_AudioPlayOnce,this };
			SEventBus::Get().Dispatch(event);
		};
		void Pause() {
			SSignalEvent event{ SSIG_AudioPause,this };
			SEventBus::Get().Dispatch(event);
		};
		void Stop() {
			SSignalEvent event{ SSIG_AudioStop,this };
			SEventBus::Get().Dispatch(event);
		};
		void Start() {
			SSignalEvent event{ SSIG_AudioStart,this };
			SEventBus::Get().Dispatch(event);
		};
		void SetVolume(float v) { volume = v;MarkDirty(); }
		void SetLoop(bool l) { is_loop = l;MarkDirty(); }
		SAudioID GetAudioID() const { return m_id; }
		SAudioID GetAudioID() { return m_id; }
		void SetAudioID(SAudioID id) { m_id = id; }
		// ★ 组件被删掉时(SEntity::DeleteComponent 会调 OnDestroy)——
		//   把 miniaudio 的 ma_sound 停掉并释放, 否则循环播放的声音会永远响着,
		//   而且 ma_sound 本身也泄漏了。
		void OnDestroy() override {
			if (m_id != UINT64_MAX) {
				SAudioManager::Get().RemovePlay(m_id);
			}
			m_id = UINT64_MAX;
		}
		static void RegisterReflection() {
			SIX_REGISTER_PROPERTY_REF(SAudioSource, source, SReflectionType::Asset);
			SIX_REGISTER_FUNC_PROPERTY(SAudioSource, PlayOnce, "PlayOnce");
			SIX_REGISTER_PROPERTY(SAudioSource, volume, SReflectionType::Float);
			SIX_REGISTER_PROPERTY(SAudioSource, is_loop, SReflectionType::Bool);
			SIX_REGISTER_PROPERTY(SAudioSource, is_imme, SReflectionType::Bool);
		}
	private:
		// ★ UINT64_MAX = "还没注册进 AudioManager"(AddPlay 失败也返回这个值)。
		//   不能用 0 —— nextid 从 0 开始, 0 是合法的音频 id, 分不清"没注册"和"第一个音"。
		SAudioID m_id = UINT64_MAX;
	};
	SIX_REGISTER_CLASS(SAudioSource)
	inline bool _reg_SAudioSource = []() {
		SAudioSource::RegisterReflection();
		return true;
	}();
}