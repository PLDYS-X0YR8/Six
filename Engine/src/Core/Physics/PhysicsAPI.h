#pragma once
#include "spch.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include "Collider.h"
#include "../Event/Event.h"

namespace Six {
	using SBodyID = uint64_t;
	using SColliderID = uint64_t;
	struct SIXAPI SMoveCommand {
		glm::vec3 deltaPos = glm::vec3(0.f);
		glm::quat deltaRot = glm::quat(1.f, 0.f, 0.f, 0.f);
	};
	enum class SCollideState {
		Enter,Stay,Exit
	};
	class SIXAPI SCollideEvent :public SEvent {
		SIX_EVENT(SCollideEvent)
	public:
		SCollideEvent(SColliderID A,SColliderID B,SCollideState s):m_collA(A),m_collB(B),m_state(s){}
		inline SColliderID GetColliderA() const { return m_collA; }
		inline SColliderID GetColliderB() const { return m_collB; }
		inline SCollideState GetState() const { return m_state; }
		std::string toString() const override {
			std::stringstream ss;
			ss << "Collide:" << m_collA << "&" << m_collB<<"("<<(int)m_state<<")";
			return ss.str();
		}
	private:
		SColliderID m_collA = 0;
		SColliderID m_collB = 0;
		SCollideState m_state = SCollideState::Enter;
	};
	class SIXAPI STriggerEvent :public SEvent {
		SIX_EVENT(STriggerEvent)
	public:
		STriggerEvent(SColliderID A, SColliderID B,SCollideState s) :m_trigA(A), m_trigB(B),m_state(s) {}
		inline SColliderID GetTriggerA() const { return m_trigA; }
		inline SColliderID GetTriggerB() const { return m_trigB; }
		inline SCollideState GetState() const { return m_state; }
		std::string toString() const override {
			std::stringstream ss;
			ss << "Trigged:" << m_trigA << "&" << m_trigB << "(" << (int)m_state << ")";
			return ss.str();
		}
	private:
		SColliderID m_trigA = 0;
		SColliderID m_trigB = 0;
		SCollideState m_state = SCollideState::Enter;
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
		virtual SBodyID CreateBody(const glm::vec3& pos,const glm::quat& rot,SColliderID colliderShape,float mass,bool isStatic,float friction) = 0;
		virtual SBodyID CreateTrigger(const glm::vec3& pos,const glm::quat& rot,SColliderID colliderShape) = 0;
		virtual SColliderID CreateCollider(const SColliderDesc& desc) = 0;
		virtual SMoveCommand GetBodyDelta(SBodyID id) = 0;

		virtual void GetBodyTransform(SBodyID id, glm::vec3& pos, glm::quat& rot) = 0;

		virtual void SetBodyTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot, bool resetVelocity) = 0;
		virtual void SetTriggerTransform(SBodyID id, const glm::vec3& pos, const glm::quat& rot) = 0;

		virtual void SetBodyAngularVelocity(SBodyID id, const glm::vec3& angVel) = 0;
		virtual void SetBodyLinearVelocity(SBodyID id, const glm::vec3& linVel) = 0;
		virtual void SetGravity(const glm::vec3& gravity) = 0;
		virtual glm::vec3 GetGravity() = 0;

		virtual void PopTriggerEvents(std::vector<STriggerEvent>& out) = 0;

		virtual void* GetColliderFromID(SColliderID id) = 0;
		virtual void* GetRigidbodyFromID(SBodyID id) = 0;
		virtual void* GetTriggerFromID(SBodyID id) = 0;

		// ★ 运行时改物理参数用(编辑器实时调参)——
		//   没有这些接口的话, Inspector 里改了碰撞体/刚体也不会有任何反应。
		//   UpdateCollider: 换碰撞体的形状与 origin 偏移(尺寸/半径/高度变了走这条)
		virtual bool UpdateCollider(SColliderID id, const SColliderParams& params) = 0;
		//   拆除: is_trigger 切换时要把旧的 body/trigger 拆了重建
		virtual void RemoveBody(SBodyID id) = 0;
		virtual void RemoveTrigger(SBodyID id) = 0;
		virtual bool RemoveCollider(SColliderID id) = 0;
		//   刚体参数
		virtual void SetBodyMass(SBodyID id, float mass) = 0;
		virtual void SetBodyFriction(SBodyID id, float friction) = 0;
		virtual void SetBodyStatic(SBodyID id, bool isStatic, float mass) = 0;

		static SPhysicsBackendAPI GetBackendAPI() { return s_backend; }
		static void SetBackendAPI(SPhysicsBackendAPI api) { s_backend = api; }
		static SPhysicsAPI* Create();
	private:
		static SPhysicsBackendAPI s_backend;
	};
}
