#pragma once
#include "spch.h"
#include "../../Component.h"
#include "Core/Physics/PhysicsAPI.h"

namespace Six {
	// ★ 碰撞体组件基类 —— Unity 式的做法:
	//   GameObject 上挂 Collider(尺寸/偏移/isTrigger) + 可选的 RigidBody(质量),
	//   两个组件互不认识, 靠 entity 关联。
	class SIXAPI SColliderComponent : public SComponent {
	public:
		glm::vec3 origin = glm::vec3(0.0f);
		bool is_trigger = false;
		std::unique_ptr<SPhysicsMaterial> mat;
		void SetID(SColliderID id) { m_id = id; }
		SColliderID GetID() const { return m_id; }
		SColliderID GetID() { return m_id; }
		void SetOBJ(SBodyID id) { m_obj = id; }
		SBodyID GetOBJID() const { return m_obj; }
		SBodyID GetOBJID() { return m_obj; }
	protected:
		SColliderID m_id = 0;
		SBodyID m_obj = 0;
	};

	class SIXAPI SBoxCollider : public SColliderComponent {
		SIX_COMPONENT(SBoxCollider)
	public:
		// ★ 这里存的是【全尺寸】(沿用旧 SRigidBody::size 的数值, 跟 Unity 的 BoxCollider.size 一致),
		//   建 Bullet 碰撞体时才 *0.5f 转成 halfExtents。
		glm::vec3 halfExtents = glm::vec3(0.5f);
		SBoxCollider() = default;
		SBoxCollider(const glm::vec3& o, const glm::vec3& s, bool isT){
			origin = o;
			halfExtents = s;
			is_trigger = isT;
		}
	};
	// ★ 反射注册 —— Inspector 要显示, 场景 json 要能反序列化
	SIX_REGISTER_CLASS_CREATABLE(SBoxCollider)
	inline bool _reg_SBoxCollider = []() {
		SIX_REGISTER_PROPERTY(SBoxCollider, halfExtents, SReflectionType::Vec3)
		SIX_REGISTER_PROPERTY(SBoxCollider, origin, SReflectionType::Vec3)
		SIX_REGISTER_PROPERTY(SBoxCollider, is_trigger, SReflectionType::Bool)
		return true;
	}();

	class SIXAPI SSphereCollider : public SColliderComponent {
		SIX_COMPONENT(SSphereCollider)
	public:
		float radius = 0.5f;
		SSphereCollider() = default;
		SSphereCollider(const glm::vec3& o, float r, bool isT){
			origin = o;
			radius = r;
			is_trigger = isT;
		}
	};
	SIX_REGISTER_CLASS_CREATABLE(SSphereCollider)
	inline bool _reg_SSphereCollider = []() {
		SIX_REGISTER_PROPERTY(SSphereCollider, radius, SReflectionType::Float)
		SIX_REGISTER_PROPERTY(SSphereCollider, origin, SReflectionType::Vec3)
		SIX_REGISTER_PROPERTY(SSphereCollider, is_trigger, SReflectionType::Bool)
		return true;
	}();

	class SIXAPI SCapsuleCollider : public SColliderComponent {
		// ★ 原来是 SIX_COMPONENT(SSphereCollider) —— 复制粘贴错,
		//   会让 Capsule 和 Sphere 的 type id 一样,
		//   CreateComponent<SCapsuleCollider>() 直接返回 sphere 组件。
		SIX_COMPONENT(SCapsuleCollider)
	public:
		float radius = 0.5f;
		float height = 1.f;
		SCapsuleCollider() = default;
		SCapsuleCollider(const glm::vec3& o, float r,float h, bool isT){
			origin = o;
			radius = r;
			height = h;
			is_trigger = isT;
		}
	};
	SIX_REGISTER_CLASS_CREATABLE(SCapsuleCollider)
	inline bool _reg_SCapsuleCollider = []() {
		SIX_REGISTER_PROPERTY(SCapsuleCollider, radius, SReflectionType::Float)
		SIX_REGISTER_PROPERTY(SCapsuleCollider, height, SReflectionType::Float)
		SIX_REGISTER_PROPERTY(SCapsuleCollider, origin, SReflectionType::Vec3)
		SIX_REGISTER_PROPERTY(SCapsuleCollider, is_trigger, SReflectionType::Bool)
		return true;
	}();
}
