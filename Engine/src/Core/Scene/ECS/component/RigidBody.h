#pragma once
#include "spch.h"
#include "../../Component.h"
// ★ SBodyID 定义在 PhysicsAPI.h 里, 本文件用到它(成员/存取器),
//   必须自己 include —— 不能靠别的头的 include 顺序侥幸拿到。
//   (之前只有 SixEngine.h 这条链是通的: Physics.h 在 RigidBody.h 之前;
//    Eng_Registry.cpp 这个 TU 第一个 include 的就是 RigidBody.h -> 直接 C2061)
#include "Core/Physics/PhysicsAPI.h"
#include <glm/glm.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

namespace Six {
	class SIXAPI SRigidBody : public SComponent, public SDirtyBase {
		SIX_COMPONENT(SRigidBody)
	public:
		float mass = 1.f;
		bool isStatic = false;
		float friction = 0.5f;
		glm::vec3 angularVelocity{ 0.f };   // 期望角速度(rad/s)
		glm::vec3 linearVelocity{ 0.f };    // 期望线速度(m/s)
		// 线速度默认不接管, 交给重力; 置 true 才会每帧写进物理世界
		// (每帧无条件写会把重力产生的速度清零, 物体会永远掉不下去)
		bool driveLinearVelocity = false;
		SRigidBody() = default;
		SRigidBody(SColliderID coll, float m, bool isS) : m_collider(coll),mass(m), isStatic(isS) {}
		void SetID(SBodyID id) { m_id = id; }
		void SetCollider(SColliderID id) { m_collider = id; }
		SBodyID GetID() const { return m_id; }
		SBodyID GetID() { return m_id; }
		SColliderID GetCollider() const { return m_collider; }
		SColliderID GetCollider() { return m_collider; }

		// ★ 脏检查: 判断 transform 是不是"被外部改过"
		//   物理每帧以【增量】的形式改 transform, 同时把改完的值记到
		//   m_syncedPos/m_syncedRot。下次同步时对比一下:
		//     一致   -> 没人动过, 继续让物理说了算
		//     不一致 -> 是 Inspector 拖的 / 程序改的, 得当成瞬移推给物理
		//   ★ 是跟"上次同步值"比, 不是跟物理当前值比:
		//     物理自己也会写 transform, 拿物理值比会把物理的写回误判成外部改动
		bool IsPositionDirty(const glm::vec3& p) const {
			return !m_synced || glm::length(p - m_syncedPos) > 1e-4f;
		}
		bool IsRotationDirty(const glm::quat& r) const {
			if (!m_synced) return true;
			// 退化四元数(长度 0)当成"脏", 让同步逻辑去纠正它
			if (glm::dot(r, r) < 1e-12f) return true;
			// ★ 判据用【相对旋转】, 不要用点积比大小:
			//   rel = r * conj(synced), 它的向量部分长度正好是 sin(θ/2)。
			//   点积阈值极难定 —— 0.99999 对应 0.51 度, 而 YSpin 每帧才转
			//   0.2 * 0.016 = 0.0032 rad ≈ 0.18 度, 永远判定成"没变",
			//   自转就传不到物理里去, 转起来一帧就被物理写回擦掉。
			//   sin(θ/2) 的阈值 1e-4 对应约 0.011 度, 余量充足;
			//   顺带天然处理了 q 和 -q 表示同一个旋转的情况。
			const glm::quat rel = r * glm::conjugate(m_syncedRot);
			const float s = glm::length(glm::vec3(rel.x, rel.y, rel.z));
			return s > 1e-4f;
		}
		void MarkSynced(const glm::vec3& p, const glm::quat& r) {
			m_syncedPos = p;
			m_syncedRot = r;
			m_synced = true;
		}

		// ★ 跟"上次同步给物理世界"的参数比 —— 质量/摩擦/静态变了要推给 Bullet。
		//   (Inspector 直接写成员内存, 不走 setter, 只能靠比对快照发现变化)
		bool IsMassDirty() const { return !m_paramsSynced || m_syncedMass != mass; }
		bool IsFrictionDirty() const { return !m_paramsSynced || m_syncedFriction != friction; }
		bool IsStaticDirty() const { return !m_paramsSynced || m_syncedStatic != isStatic; }
		void MarkParamsSynced() {
			m_syncedMass = mass;
			m_syncedFriction = friction;
			m_syncedStatic = isStatic;
			m_paramsSynced = true;
		}
	private:
		SBodyID m_id = 0;
		SColliderID m_collider = 0;
		glm::vec3 m_syncedPos{ 0.f };
		glm::quat m_syncedRot{ 1.f, 0.f, 0.f, 0.f };
		bool m_synced = false;
		// ★ 物理参数快照(质量/摩擦/静态) —— 跟 transform 的同步基准是两回事
		float m_syncedMass = 1.f;
		float m_syncedFriction = 0.5f;
		bool m_syncedStatic = false;
		bool m_paramsSynced = false;
	};
	// ★ 反射注册 —— Inspector 要显示全部 C/P/S
	//   注意: m_id/m_syncedPos/m_syncedRot/m_synced 是【私有】的脏检查基准,
	//   暴露出来用户一改就破坏"外部改动识别", 所以不注册。
	SIX_REGISTER_CLASS_CREATABLE(SRigidBody)
	inline bool _reg_SRigidBody = []() {
		SIX_REGISTER_PROPERTY(SRigidBody, mass, SReflectionType::UFloat)
		SIX_REGISTER_PROPERTY(SRigidBody, isStatic, SReflectionType::Bool)
		SIX_REGISTER_PROPERTY(SRigidBody, friction, SReflectionType::Float)
		// ★ 运动意图(不是当前速度): 物理系统每帧把这些写进物理世界
		SIX_REGISTER_PROPERTY(SRigidBody, angularVelocity, SReflectionType::Vec3)
		SIX_REGISTER_PROPERTY(SRigidBody, linearVelocity, SReflectionType::Vec3)
		SIX_REGISTER_PROPERTY(SRigidBody, driveLinearVelocity, SReflectionType::Bool)
		return true;
	}();
}