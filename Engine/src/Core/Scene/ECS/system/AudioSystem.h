#pragma once
#include "sixcore.h"
#include "../../System.h"
#include "Core/Audio/AudioManager.h"

namespace Six {
	class SIXAPI SAudioSystem : public SSystem {
		SIX_SYSTEM(SAudioSystem)
	public:
		SAudioSystem() = default;
		virtual ~SAudioSystem() = default;
		SAudioSystem(const SAudioSystem&) = delete;
		SAudioSystem& operator=(const SAudioSystem&) = delete;
		SAudioSystem(SAudioSystem&&) = default;
		SAudioSystem& operator=(SAudioSystem&&) = default;
		virtual bool Init() override;
		virtual void Update() override;
		virtual void End() override;
		virtual void OnEvent(SEvent& e) override;
	private:
		void CheckDirty();
	};
	SIX_REGISTER_CLASS(SAudioSystem)
}