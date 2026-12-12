#include "spch.h"
#include "AudioSystem.h"
#include "../component/AudioSource.h"
#include "../../Entity.h"
#include "../../../Log.h"
#include "../../../Event/Signal.h"

namespace Six {
	bool SAudioSystem::Init() {
		bool res = SAudioManager::Get().Init();
		if (!res) {
			SIXLOG(SLogLevel::Error, "Failed to init audio engine!", "Audio");
		}
		auto audioEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SAudioSource>();});
		for (auto& entity : audioEntities) {
			const auto& audio = entity->GetComponent<SAudioSource>();
			if (!audio) continue;
			audio->SetAudioID(SAudioManager::Get().AddPlay(audio->source, audio->is_imme, audio->is_loop, audio->volume));
		}
		return res;
	}

	void SAudioSystem::Update() {
		CheckDirty();
	}

	void SAudioSystem::End() {
		return SAudioManager::Get().Shutdown();
	}
	void SAudioSystem::OnEvent(SEvent& e)
	{
		if (e.is<SSignalEvent>()) {
			auto event = static_cast<SSignalEvent*>(&e);
			switch (event->GetInfo()) {
			case SSIG_AudioPlayOnce:
			{
				SAudioManager::Get().PlayOnce(event->GetSender<SAudioSource>()->source);
				break;
			}
			case SSIG_AudioStop:
			{
				SAudioManager::Get().PlayStop(event->GetSender<SAudioSource>()->GetAudioID());
				break;
			}
			case SSIG_AudioPause:
			{
				SAudioManager::Get().PlayPause(event->GetSender<SAudioSource>()->GetAudioID());
				break;
			}
			case SSIG_AudioStart:
			{
				SAudioManager::Get().Play(event->GetSender<SAudioSource>()->GetAudioID());
				break;
			}
			}
		}
	}

	void Six::SAudioSystem::CheckDirty()
	{
		auto audioEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SAudioSource>();});
		for (size_t i = 0; i < audioEntities.size(); i++)
		{
			if (auto aud = audioEntities[i]->GetComponent<SAudioSource>())
			{
				if (aud->IsDirty())
				{
					SAudioManager::Get().SetLoop(aud->GetAudioID(), aud->is_loop);
					SAudioManager::Get().SetVolume(aud->GetAudioID(), aud->volume);
					aud->ClearDirty();
				}
			}
		}
	}
}