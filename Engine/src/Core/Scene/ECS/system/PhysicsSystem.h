#pragma once
#include "sixcore.h"
#include "../../System.h"
#include "Core/Physics/Physics.h"

namespace Six {
	class SIXAPI SPhysicsSystem : public SSystem {
		SIX_SYSTEM(SPhysicsSystem)
	public:
		SPhysicsSystem() = default;
		virtual ~SPhysicsSystem() = default;
		SPhysicsSystem(const SPhysicsSystem&) = delete;
		SPhysicsSystem& operator=(const SPhysicsSystem&) = delete;
		SPhysicsSystem(SPhysicsSystem&&) = default;
		SPhysicsSystem& operator=(SPhysicsSystem&&) = default;
		virtual bool Init() override;
		virtual void Update() override;
		virtual void End() override;
	};
	// ★ System 是场景级唯一的 -> 不生成"新建实例"工厂
	SIX_REGISTER_CLASS(SPhysicsSystem)
}