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
		SPhysics::Get().SetGravity(gravity);
		// ★ 所有碰撞体统一处理(盒/球/胶囊)—— 形状由各组件的 GetParams() 决定
		for (auto* coll : CollectColliders()) {
			auto* owner = coll->GetOwner();
			if (!owner) continue;
			auto* trans = owner->GetComponent<STransform>();
			if (!trans) continue;
			const SColliderParams params = coll->GetParams();   // ← 各形状自己填
			SColliderDesc desc;
			desc.shape = params.shape;
			desc.origin = params.origin;
			desc.extents = params.extents;
			desc.radius = params.radius;
			desc.height = params.height;
			SColliderID colliderId = SPhysics::Get().CreateCollider(desc);
			if (colliderId == 0) continue;
			coll->SetID(colliderId);
			coll->MarkParamsSynced();
			auto* rigid = owner->GetComponent<SRigidBody>();
			if (coll->is_trigger) {
				coll->SetOBJ(SPhysics::Get().CreateTrigger(trans->position, trans->rotation, colliderId));
			}
			else if (rigid) {
				SBodyID bodyId = SPhysics::Get().CreateBody(trans->position, trans->rotation, colliderId,
					rigid->mass, rigid->isStatic, rigid->friction);
				rigid->SetID(bodyId);
				rigid->MarkSynced(trans->position, trans->rotation);
				rigid->MarkParamsSynced();
				coll->SetOBJ(bodyId);
			}
			else {
				SBodyID bodyId = SPhysics::Get().CreateBody(trans->position, trans->rotation, colliderId,
					0.f, /*isStatic*/true, 0.5f);
				coll->SetOBJ(bodyId);
			}
		}
		return ok;
	}
	void SPhysicsSystem::Update() {
		// ★ 先把 Inspector 改过的物理参数推给物理世界, 再步进
		CheckDirty();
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
		for (auto* coll : CollectColliders()) {
			if (!coll->is_trigger) continue;
			auto* owner = coll->GetOwner();
			if (!owner) continue;
			auto* trans = owner->GetComponent<STransform>();
			if (!trans) continue;
			SPhysics::Get().SetTriggerTransform(coll->GetOBJID(), trans->position, trans->rotation);
		}
		// ⑥ 产出并派发 trigger 事件
		std::vector<STriggerEvent> trigEvents;
		SPhysics::Get().PopTriggerEvents(trigEvents);
		for (auto& ev : trigEvents) SEventBus::Get().Dispatch(ev);
	}
	// ★ 运行时改物理参数 -> 立刻推给物理世界。
	//   Inspector 是【直接写成员内存】的, 不走 setter -> setter 里的 MarkDirty 不会被调用;
	//   所以只能靠"每帧跟上次同步的快照比对"来发现变化。
	void SPhysicsSystem::CheckDirty() {
		if (IsDirty()) {
			SPhysics::Get().SetGravity(gravity);
			ClearDirty();
		}

		const auto entities = m_owner->FilterRecursive([](const SEntity&) { return true; });

		// ② 碰撞体: 形状/偏移变了换形状; is_trigger 变了只能重建
		for (auto* entity : entities) {
			for (auto* comp : entity->GetComponents()) {
				auto* coll = dynamic_cast<SColliderComponent*>(comp);
				if (!coll || !coll->IsDirty()) continue;
				if (coll->GetID() != 0) {
					if (coll->IsParamsDirty()) {
						SPhysics::Get().UpdateCollider(coll->GetID(), coll->GetParams());
					}
					if (coll->IsTriggerDirty()) {
						RebuildColliderObject(entity, coll);
					}
				}
				coll->MarkParamsSynced();
				coll->ClearDirty();
			}
		}

		// ③ 刚体: 质量 / 摩擦 / 静态
		for (auto* entity : entities) {
			for (auto* comp : entity->GetComponents()) {
				auto* rigid = dynamic_cast<SRigidBody*>(comp);
				if (!rigid || !rigid->IsDirty() || rigid->GetID() == 0) continue;
				if (rigid->IsStaticDirty()) {
					SPhysics::Get().SetBodyStatic(rigid->GetID(), rigid->isStatic, rigid->mass);
				}
				if (rigid->IsMassDirty()) {
					SPhysics::Get().SetBodyMass(rigid->GetID(), rigid->mass);
				}
				if (rigid->IsFrictionDirty()) {
					SPhysics::Get().SetBodyFriction(rigid->GetID(), rigid->friction);
				}
				rigid->MarkParamsSynced();
				rigid->ClearDirty();
			}
		}
	}

	// ★ is_trigger 变了 -> body/trigger 要换类型, Bullet 里没法原地改,
	//   只能把旧的拆了按新类型重建(会丢一点速度/状态, Unity 也是这么做的)
	void SPhysicsSystem::RebuildColliderObject(SEntity* entity, SColliderComponent* coll) {
		auto* trans = entity->GetComponent<STransform>();
		if (!trans) return;
		// ① 拆掉旧的 —— 旧的可能是 body 也可能是 trigger, 两个都试一遍(找不到就是 no-op)
		if (coll->GetOBJID() != 0) {
			SPhysics::Get().RemoveBody(coll->GetOBJID());
			SPhysics::Get().RemoveTrigger(coll->GetOBJID());
			coll->SetOBJ(0);
		}
		// ② 按新类型重建
		auto* rigid = entity->GetComponent<SRigidBody>();
		if (coll->is_trigger) {
			coll->SetOBJ(SPhysics::Get().CreateTrigger(trans->position, trans->rotation, coll->GetID()));
		}
		else if (rigid) {
			SBodyID bodyId = SPhysics::Get().CreateBody(trans->position, trans->rotation, coll->GetID(),
				rigid->mass, rigid->isStatic, rigid->friction);
			rigid->SetID(bodyId);
			rigid->MarkSynced(trans->position, trans->rotation);
			rigid->MarkParamsSynced();
			coll->SetOBJ(bodyId);
		}
		else {
			// ★ 只有碰撞体没有刚体 -> 静态碰撞体(Unity 的 Static Collider)
			SBodyID bodyId = SPhysics::Get().CreateBody(trans->position, trans->rotation, coll->GetID(),
				0.f, /*isStatic*/true, 0.5f);
			coll->SetOBJ(bodyId);
		}
	}

	std::vector<SColliderComponent*> SPhysicsSystem::CollectColliders() {
		std::vector<SColliderComponent*> res;
		for (auto* e : m_owner->FilterRecursive([](const SEntity&) { return true; })) {
			for (auto* c : e->GetComponents()) {
				if (auto* cc = dynamic_cast<SColliderComponent*>(c)) res.push_back(cc);
			}
		}
		return res;
	}

	void SPhysicsSystem::End() {
		SPhysics::Get().Shutdown();
	}
	void SPhysicsSystem::OnEvent(SEvent& e)
	{
		if (e.is<SSignalEvent>())
		{
			SSignalEvent& ev = static_cast<SSignalEvent&>(e);
			if (ev.GetInfo() == SSIG_ColliderAdded)
			{
				auto coll = ev.GetSender<SColliderComponent>();
				if (!coll) return;
				SColliderParams param = coll->GetParams();
				SColliderDesc desc;
				desc.extents = param.extents;
				desc.height = param.height;
				desc.isTrigger = coll->is_trigger;
				desc.mat.reset(coll->mat.get());
				desc.origin = param.origin;
				desc.radius = param.radius;
				desc.shape = param.shape;
				auto* owner = coll->GetOwner();
				if (!owner) return;
				auto* rigid = owner->GetComponent<SRigidBody>();
				if (!rigid) return;
				SColliderID colliderId = SPhysics::Get().CreateCollider(desc);
				if (colliderId == 0) return;
				coll->SetID(colliderId);
				rigid->SetCollider(coll->GetID());
				coll->SetOBJ(rigid->GetID());
			}
		}
	}
}
