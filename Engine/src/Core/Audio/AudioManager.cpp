#include "spch.h"
#include "AudioManager.h"
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
#include "../Log.h"

namespace Six {
	bool SAudioManager::Init() {
		if (m_engine) return true;
		m_engine = std::make_unique<ma_engine>();
		ma_result res = ma_engine_init(NULL, m_engine.get());
		if (res != MA_SUCCESS) {
			SIXLOG(SLogLevel::Error, "Failed to init audio engine! Error code: " + std::to_string(res), "Audio");
			m_engine.reset();
			return false;
		}
		return true;
	}

	void SAudioManager::Shutdown() {
		if (m_engine) {
			ma_engine_uninit(m_engine.get());
			m_engine.reset();
		}
	}

	void SAudioManager::PlayOnce(const SAssetsHandle& handle)
	{
		if (!m_engine) return;

		auto audioRes = SAssetsManager::GetInstance().GetAssetAs<SAudioRes>(handle.uuid);
		if (audioRes) {
			PlayOnce(audioRes);
		}
	}

	void SAudioManager::PlayOnce(std::shared_ptr<SAudioRes> audioRes)
	{
		if (!m_engine || !audioRes) return;
		const std::string path = audioRes->GetAudioPath();
		ma_result res = ma_engine_play_sound(m_engine.get(), path.c_str(), nullptr);
		if (res != MA_SUCCESS) {
			SIXLOG(SLogLevel::Warning, "Failed to play sound: " + audioRes->GetAudioPath(), "Audio");
		}
	}

	SAudioID SAudioManager::AddPlay(const SAssetsHandle& handle,bool start, bool loop, float vol)
	{
		if (!m_engine) return UINT64_MAX;
		if (vol > 1.f)
		{
			SIXLOG(SLogLevel::Warning, "The volume is loud,please set a healthy volume", "Healthy Tips");
		}
		else if (vol < 0.f || std::isnan(vol)) {
			SIXLOG(SLogLevel::Warning, "The volume is uncorrected,please set a corrected volume", "Audio");
		}
		auto audioRes = SAssetsManager::GetInstance().GetAssetAs<SAudioRes>(handle.uuid);
		if (audioRes) {
			uint64_t id = nextid++;
			ma_sound* s = new ma_sound();
			const ma_result res = ma_sound_init_from_file(
				m_engine.get(), audioRes->GetAudioPath().c_str(),
				MA_SOUND_FLAG_DECODE, NULL, NULL, s);          
			if (res != MA_SUCCESS) {                           
				SIXLOG(SLogLevel::Warning, "Failed to init sound: " + audioRes->GetAudioPath()
					+ " (code " + std::to_string(res) + ")", "Audio");
				delete s;
				return UINT64_MAX;
			}
			ma_sound_set_looping(s, loop ? MA_TRUE : MA_FALSE);
			ma_sound_set_volume(s,vol);
			if(start) ma_sound_start(s);
			m_sounds[id] = s;
			return id;
		}
		else {
			SIXLOG(SLogLevel::Warning, "Failed to add in play list: " + audioRes->GetAudioPath(), "Audio");
			return UINT64_MAX;
		}
	}

	void SAudioManager::PlayStop(SAudioID id)
	{
		if (!m_engine) return;

		if(m_sounds.contains(id)){
			if (auto sound = m_sounds[id]) {
				ma_sound_stop(sound);
				ma_sound_seek_to_pcm_frame(sound, 0);
			}
			else {
				SIXLOG(SLogLevel::Warning, std::format("Failed to stop because {} is nullptr", id), "Audio");
			}
		}
	}

	void SAudioManager::PlayPause(SAudioID id)
	{
		if (!m_engine) return;
		if (m_sounds.contains(id)) {
			if (auto sound = m_sounds[id]) {
				ma_sound_stop(sound);
			}
			else {
				SIXLOG(SLogLevel::Warning, std::format("Failed to pause because {} is nullptr", id), "Audio");
			}
		}
	}

	void SAudioManager::Play(SAudioID id)
	{
		if (!m_engine) return;
		if (m_sounds.contains(id)) {
			if (auto sound = m_sounds[id]) {
				ma_sound_start(sound);
			}
			else {
				SIXLOG(SLogLevel::Warning, std::format("Failed to start because {} is nullptr", id), "Audio");
			}
		}
	}

	void SAudioManager::SetLoop(SAudioID id, bool loop)
	{
		if (!m_engine) return;
		if (m_sounds.contains(id)) {
			if (auto sound = m_sounds[id]) {
				ma_sound_set_looping(sound,(int)loop);
			}
			else {
				SIXLOG(SLogLevel::Warning, std::format("Failed to set loop because {} is nullptr", id), "Audio");
			}
		}
	}

	void SAudioManager::SetVolume(SAudioID id, float vol)
	{
		if (!m_engine) return;
		float resvol = vol;
		if (vol > 1.f)
		{
			SIXLOG(SLogLevel::Warning, "The volume is loud,please set a healthy volume", "Healthy Tips");
		}
		else if (vol < 0.f || std::isnan(vol)) {
			SIXLOG(SLogLevel::Warning, "The volume is uncorrected,please set a corrected volume", "Audio");
			resvol = 0.f;
		}
		if (m_sounds.contains(id)) {
			if (auto sound = m_sounds[id]) {
				ma_sound_set_volume(sound, resvol);
			}
			else {
				SIXLOG(SLogLevel::Warning, std::format("Failed to set volume because {} is nullptr", id), "Audio");
			}
		}
	}

	// ★ 停掉并彻底释放一个 ma_sound。
	//   ma_sound 是 new 出来的 -> 必须 uninit + delete, 只 stop 会漏内存。
	void SAudioManager::RemovePlay(SAudioID id) {
		if (id == UINT64_MAX) return;
		auto it = m_sounds.find(id);
		if (it == m_sounds.end()) return;
		ma_sound* sound = it->second;
		m_sounds.erase(it);
		if (!sound) return;
		if (m_engine) {
			ma_sound_stop(sound);
			ma_sound_uninit(sound);
		}
		delete sound;
	}

	void SAudioManager::SetGlobalVolume(float vol)
	{
		float resvol = 0.f;
		if (!m_engine) return;
		resvol = vol;
		if (vol > 1.f)
		{
			SIXLOG(SLogLevel::Warning, "The volume is loud,please set a healthy volume", "Healthy Tips");
		}
		else if (vol < 0.f||std::isnan(vol)) {
			SIXLOG(SLogLevel::Warning, "The volume is uncorrected,please set a corrected volume", "Audio");
			resvol = 0.f;
		}
		ma_engine_set_volume(m_engine.get(), resvol);
	}

	SAudioManager::~SAudioManager() {
		Shutdown();
	}

	SAudioManager::SAudioManager() = default;
}