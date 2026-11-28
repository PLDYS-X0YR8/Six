#include "spch.h"
#include "PhysicsSystem.h"
#include "Core/AppContext.h"
#include "Core/Timer.h"
#include "Core/Scene/ECS/component/Transform.h"
#include "Core/Scene/ECS/component/RigidBody.h"
#include "Core/Scene/ECS/component/Collider.h"
#include "Core/Event/EventBus.h"

namespace Six {
	bool SPhysicsSystem::Init() {
		bool ok = SPhysics::Get().Init();
		auto rigidEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SRigidBody>() && e.HasComponent<STransform>();});
		auto collEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SBoxCollider>() && e.HasComponent<STransform>();});
		for (auto& entity : collEntities) {
			const auto& coll = entity->GetComponent<SBoxCollider>();
			const auto& trans = entity->GetComponent<STransform>();
			if (!coll || !trans) continue;
			// ① 建碰撞体
			SColliderDesc desc;
			desc.shape = SColliderShape::Box;
			desc.origin = coll->origin;
			desc.halfExtents = coll->halfExtents * 0.5f;   // ★ 全尺寸 -> 半长
			SColliderID colliderId = SPhysics::Get().CreateCollider(desc);
			if (colliderId == 0) continue;
			coll->SetID(colliderId);
			const auto& rigid = entity->GetComponent<SRigidBody>();
			if (coll->is_trigger) {
				coll->SetOBJ(SPhysics::Get().CreateTrigger(trans->position, trans->rotation, colliderId));
			}
			else if (rigid) {
				SBodyID bodyId = SPhysics::Get().CreateBody(trans->position, trans->rotation, colliderId,
					rigid->mass, rigid->isStatic, rigid->friction);
				rigid->SetID(bodyId);
				rigid->MarkSynced(trans->position, trans->rotation);
				coll->SetOBJ(bodyId);
			}
			else {
				// ★ 只有碰撞体没有刚体 -> 静态碰撞体(Unity 的 Static Collider)
				SBodyID bodyId = SPhysics::Get().CreateBody(trans->position, trans->rotation, colliderId,
					0.f, /*isStatic*/true, 0.5f);
				coll->SetOBJ(bodyId);
			}
		}
		return ok;
	}
	void SPhysicsSystem::Update() {
		auto rigidEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SRigidBody>() && e.HasComponent<STransform>();});
		auto collEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SBoxCollider>() && e.HasComponent<STransform>();});
		for (auto& entity : rigidEntities) {
			const auto& rigid = entity->GetComponent<SRigidBody>();
			const auto& trans = entity->GetComponent<STransform>();
			if (!rigid || !trans || rigid->GetID() == 0) continue;

			bool posDirty = rigid->IsPositionDirty(trans->position);
			bool rotDirty = rigid->IsRotationDirty(trans->rotation);
			if (!posDirty && !rotDirty) continue;

			SPhysics::Get().SetBodyTransform(rigid->GetID(), trans->position, trans->rotation, true);
			rigid->MarkSynced(trans->position, trans->rotation);
		}
		for (auto& entity : rigidEntities) {
			const auto& rigid = entity->GetComponent<SRigidBody>();
			if (!rigid || rigid->GetID() == 0 || rigid->isStatic) continue;
			SPhysics::Get().SetBodyAngularVelocity(rigid->GetID(), rigid->angularVelocity);
			if (rigid->driveLinearVelocity) {
				SPhysics::Get().SetBodyLinearVelocity(rigid->GetID(), rigid->linearVelocity);
			}
		}

		// ③ 步进
		SPhysics::Get().Update(SGetTimer()->deltatime);
		for (auto& entity : rigidEntities) {
			const auto& rigid = entity->GetComponent<SRigidBody>();
			const auto& trans = entity->GetComponent<STransform>();
			if (!rigid || !trans || rigid->GetID() == 0 || rigid->isStatic) continue;

			auto cmd = SPhysics::Get().GetBodyDelta(rigid->GetID());
			trans->position += cmd.deltaPos;
			// 旋转增量是世界空间的相对旋转, 左乘到旧朝向上
			trans->rotation = glm::normalize(cmd.deltaRot * trans->rotation);
			// 回写完的值同步记一份, 阶段①就靠它判断"外部有没有动过"
			rigid->MarkSynced(trans->position, trans->rotation);
		}
		// ⑤ trigger 的 transform 同步
		for (auto& entity : collEntities) {
			const auto& coll = entity->GetComponent<SBoxCollider>();
			const auto& trans = entity->GetComponent<STransform>();
			if (!coll || !trans || !coll->is_trigger) continue;
			SPhysics::Get().SetTriggerTransform(coll->GetOBJID(), trans->position, trans->rotation);
		}
		// ⑥ 产出并派发 trigger 事件
		std::vector<STriggerEvent> trigEvents;
		SPhysics::Get().PopTriggerEvents(trigEvents);
		for (auto& ev : trigEvents) SEventBus::Get().Dispatch(ev);
	}
	void SPhysicsSystem::End() {
		SPhysics::Get().Shutdown();
	}
}
