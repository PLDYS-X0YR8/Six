#pragma once
#include "spch.h"
#include "PhysicsAPI.h"

namespace Six {
	class SIXAPI SPhysics {
	public:
		static SPhysics& Get() {
			static SPhysics p;
			return p;
		}
		bool Init();
		void Update(float deltatime);
		void Shutdown();
	private:
		std::unique_ptr<SPhysicsAPI> m_physicsApi;
	};
}