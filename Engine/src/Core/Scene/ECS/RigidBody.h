#pragma once
#include "spch.h"
#include "../Component.h"
#include <glm/glm.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

namespace Six {
	class SIXAPI SRigidBody : public SComponent {
		SIX_COMPONENT(SRigidBody)
	public:
		glm::vec3 size{ 1.f, 1.f, 1.f };
		float mass = 1.f;
		bool isStatic = false;
		// 接触摩擦系数(Bullet 默认 0.5)。
		// ★ 摩擦会吃掉自转: 刚体落到桌面上以后, 4 个接触点的摩擦约束
		//   产生反向力矩, 一步就把绕接触法线的角速度清零。
		//   想让"期望角速度"在落地后还能维持, 把这个值调低(比如 0)。
		float friction = 0.5f;

		// ★ 运动意图(注意: 不是 transform!)
		//   上层程序/组件只表达"我希望它怎么动", 物理系统每帧把这些写进物理世界,
		//   之后真正怎么动由物理去积分, 结果再以【增量】回到 transform 上。
		//   —— 程序不再直接抢 transform, 也就不会再和物理打架。
		//   (以前 YSpin 每帧直接 t->Rotate(...), 结果被物理每帧写回擦掉, 自转根本不生效)
		glm::vec3 angularVelocity{ 0.f };   // 期望角速度(rad/s)
		glm::vec3 linearVelocity{ 0.f };    // 期望线速度(m/s)
		// 线速度默认不接管, 交给重力; 置 true 才会每帧写进物理世界
		// (每帧无条件写会把重力产生的速度清零, 物体会永远掉不下去)
		bool driveLinearVelocity = false;
		SRigidBody() = default;
		SRigidBody(const glm::vec3& s, float m, bool isS) : size(s), mass(m), isStatic(isS) {}
		void SetID(SBodyID id) { m_id = id; }
		SBodyID GetID() const { return m_id; }
		SBodyID GetID() { return m_id; }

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
	private:
		SBodyID m_id = 0;
		glm::vec3 m_syncedPos{ 0.f };
		glm::quat m_syncedRot{ 1.f, 0.f, 0.f, 0.f };
		bool m_synced = false;
	};
}