#pragma once
#include "spch.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace Six {
	using SBodyID = uint64_t;
	// ★ 增量语义: 描述"刚体在这一帧移动了多少", 而不是绝对位姿。
	//   deltaPos: 这一帧的位移增量(世界空间)
	//   deltaRot: 这一帧的旋转增量(相对旋转, 世界空间左乘到旧朝向上)
	//   上层拿它往 entity 的 transform 上叠加, 于是"物理怎么动"和
	//   "程序想怎么动"变成同一种表达, 不会互相覆盖。
	struct SIXAPI SMoveCommand {
		glm::vec3 deltaPos = glm::vec3(0.f);
		glm::quat deltaRot = glm::quat(1.f, 0.f, 0.f, 0.f);
	};
	class SIXAPI SPhysicsAPI {
	public:
		enum class SPhysicsBackendAPI {
			Bullet,
			Jolt,
			Box3d
		};
		virtual ~SPhysicsAPI() = default;
		virtual bool Init() = 0;
		virtual void Step(float deltatime) = 0;
		virtual void Shutdown() = 0;
		// friction: 接触摩擦系数(Bullet 默认 0.5)。
		//   ★ 它会【吃掉自转】: 刚体落在桌面上以后, 4 个接触点的摩擦约束
		//     会产生反向力矩, 一步就把绕接触法线的角速度清零。
		//     而且 Bullet 里没有任何 hook 能插到"求解器之后、积分之前"
		//     (internalTickCallback 在 integrateTransforms 之后才调用),
		//     所以想让"期望角速度"在落地后还能维持, 只能把摩擦调低。
		virtual SBodyID CreateBody(const glm::vec3& pos, const glm::vec3& size, float mass, bool isStatic, float friction) = 0;

		// 取"自上次取走以后, 刚体一共移动了多少"。
		// ★ 一次性消费语义: 同一个 body 连续取两次, 第二次是 0。
		virtual SMoveCommand GetBodyDelta(SBodyID id) = 0;

		// 物理世界的权威位姿(绝对值)。调试/校正用。
		virtual void GetBodyTransform(SBodyID id, glm::vec3& pos, glm::quat& rot) = 0;

		// teleport: 把刚体直接搬到指定位姿。
		// teleport 不是"物理运动", 所以内部的增量基准会一起重置,
		// 不会出现"瞬移的距离被算进下一帧的增量"这种鬼事。
		// resetVelocity = true 表示位置跳变, 线速度/力要清零。
		virtual void SetBodyTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot, bool resetVelocity) = 0;

		// ★ 运动意图: 上层(程序/组件)只表达"我希望它怎么动",
		//   物理系统每帧把这些写进物理世界, 之后怎么动由物理去积分。
		//   —— 程序不再抢物理的方向盘。
		virtual void SetBodyAngularVelocity(SBodyID id, const glm::vec3& angVel) = 0;
		virtual void SetBodyLinearVelocity(SBodyID id, const glm::vec3& linVel) = 0;

		static SPhysicsBackendAPI GetBackendAPI() { return s_backend; }
		static void SetBackendAPI(SPhysicsBackendAPI api) { s_backend = api; }
		static SPhysicsAPI* Create();
	private:
		static SPhysicsBackendAPI s_backend;
	};
}
