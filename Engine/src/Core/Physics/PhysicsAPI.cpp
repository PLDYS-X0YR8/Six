#include "spch.h"
#include "PhysicsAPI.h"
#include "../Platform/Bullet/BulletPhysicsAPI.h"

namespace Six {
	SPhysicsAPI::SPhysicsBackendAPI SPhysicsAPI::s_backend = SPhysicsAPI::SPhysicsBackendAPI::Bullet;
	SPhysicsAPI* SPhysicsAPI::Create() {
		switch (s_backend) {
		case SPhysicsBackendAPI::Bullet:return new S_BulletPhysicsAPI();
		}
		return nullptr;
	}
}