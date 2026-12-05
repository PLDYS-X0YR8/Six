#pragma once
#include "spch.h"
#include "../Assets/AssetsManager.h"
#include "Audio.h"

class ma_engine;
class ma_sound;

namespace Six {
	using SAudioID = uint64_t;
	class SIXAPI SAudioManager {
	public:
		SAudioManager();
		~SAudioManager();
		SAudioManager(const SAudioManager&) = delete;
		SAudioManager& operator=(const SAudioManager&) = delete;
		static SAudioManager& Get() {
			static SAudioManager instance;
			return instance;
		}
		bool Init();
		void Shutdown();
		void PlayOnce(const SAssetsHandle& handle);
		void PlayOnce(std::shared_ptr<SAudioRes> audioRes);
		SAudioID AddPlay(const SAssetsHandle& handle,bool play,bool loop,float vol=1.f);
		void PlayStop(SAudioID id);
		void PlayPause(SAudioID id);
		void Play(SAudioID id);
		void SetLoop(SAudioID id, bool loop);
		void SetVolume(SAudioID id, float vol);
		void SetGlobalVolume(float vol);
		// ★ 彻底释放一个 ma_sound —— 组件被删掉时用。
		//   光 PlayStop 不够: 循环音会停, 但 ma_sound 本身还占着内存。
		void RemovePlay(SAudioID id);
	private:
		std::unique_ptr<ma_engine> m_engine;
		std::unordered_map<SAudioID, ma_sound*> m_sounds;
		SAudioID nextid = 0;
	};
}