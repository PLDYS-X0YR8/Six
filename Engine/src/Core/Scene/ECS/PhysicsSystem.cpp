#include "spch.h"
#include "Core/Scene/ECS/PhysicsSystem.h"
#include "Core/AppContext.h"
#include "Core/Timer.h"
#include "Transform.h"
#include "RigidBody.h"

namespace Six {
	bool SPhysicsSystem::Init() {
		bool ok = SPhysics::Get().Init();
		auto rigidEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SRigidBody>() && e.HasComponent<STransform>();});
		for (auto& entity : rigidEntities) {
			const auto& rigid = entity->GetComponent<SRigidBody>();
			const auto& trans = entity->GetComponent<STransform>();
			if (!rigid || !trans) continue;
			rigid->SetID(SPhysics::Get().CreateBody(trans->position, rigid->size, rigid->mass, rigid->isStatic, rigid->friction));
			// 建完体就把 transform 记成"已同步", 免得第一帧被当成"外部改过"多推一次
			rigid->MarkSynced(trans->position, trans->rotation);
		}
		return ok;
	}
	void SPhysicsSystem::Update() {
		auto rigidEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SRigidBody>() && e.HasComponent<STransform>();});

		// ① 外部改了 transform -> 当成"瞬移"推给物理
		//    Inspector 拖动 / 程序直接改 transform 时走这条通道。
		//    少了它:
		//      静态体的碰撞盒不跟着搬家(画面动了, 碰撞还在原地)
		//      动态体刚拖的位置会被物理的增量回写覆盖掉(弹回原位)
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

		// ② 运动意图 -> 物理
		//    ★ 物理系统是唯一的驱动力: 这里把"期望角速度/线速度"写进物理世界,
		//      之后由物理去积分, 我们不自己去转 transform。
		//    顺序很重要: 必须在①之后 —— ①的瞬移会清掉速度, 得让②再写回来。
		for (auto& entity : rigidEntities) {
			const auto& rigid = entity->GetComponent<SRigidBody>();
			if (!rigid || rigid->GetID() == 0 || rigid->isStatic) continue;
			SPhysics::Get().SetBodyAngularVelocity(rigid->GetID(), rigid->angularVelocity);
			// 线速度只有明确接管时才写, 否则会把重力产生的速度清零
			if (rigid->driveLinearVelocity) {
				SPhysics::Get().SetBodyLinearVelocity(rigid->GetID(), rigid->linearVelocity);
			}
		}

		// ③ 步进
		SPhysics::Get().Update(SGetTimer()->deltatime);

		// ④ 物理 -> transform: 以【增量】回写
		//    transform 不再被物理"覆盖", 而是被物理的增量推动。
		//    这样"程序改了 transform"和"物理要动它"能同时成立, 不会互相踩。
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
	}
	void SPhysicsSystem::End() {
		SPhysics::Get().Shutdown();
	}
}
