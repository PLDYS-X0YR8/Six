#pragma once
#include "spch.h"
#include "../../Component.h"
#include "Core/Physics/PhysicsAPI.h"
#include "Core/Event/Signal.h"

namespace Six {
	// ★ 碰撞体组件基类 —— Unity 式的做法:
	//   GameObject 上挂 Collider(尺寸/偏移/isTrigger) + 可选的 RigidBody(质量),
	//   两个组件互不认识, 靠 entity 关联。
	class SIXAPI SColliderComponent : public SComponent, public SDirtyBase {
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

		// ★ 描述"物理意义上的形状" —— 各派生类自己填(尺寸/半径/高度)。
		//   origin 是碰撞体相对实体原点的局部偏移(Unity 的 center)。
		virtual SColliderParams GetParams() const = 0;

		// ★ 跟"上次同步给物理世界"的参数比 —— 变了就得换物理形状。
		//   (Inspector 直接写成员内存, 不走 setter, 只能靠比对快照发现变化)
		bool IsParamsDirty() const { return !m_synced || !(m_syncedParams == GetParams()); }
		bool IsTriggerDirty() const { return !m_synced || m_syncedTrigger != is_trigger; }
		void MarkParamsSynced() {
			m_syncedParams = GetParams();
			m_syncedTrigger = is_trigger;
			m_synced = true;
		}
		void OnAdd() {
			SSignalEvent ev{SSIG_ColliderAdded,this};
			SEventBus::Get().Dispatch(ev);	
		}
	protected:
		SColliderID m_id = 0;
		SBodyID m_obj = 0;
		SColliderParams m_syncedParams;
		bool m_syncedTrigger = false;
		bool m_synced = false;
	};

	class SIXAPI SBoxCollider : public SColliderComponent {
		SIX_COMPONENT(SBoxCollider)
	public:
		// ★ 这里存的是【全尺寸】(沿用旧 SRigidBody::size 的数值, 跟 Unity 的 BoxCollider.size 一致),
		//   建 Bullet 碰撞体时才 *0.5f 转成 halfExtents。
		glm::vec3 extents = glm::vec3(0.5f);
		SBoxCollider() = default;
		SBoxCollider(const glm::vec3& o, const glm::vec3& s, bool isT){
			origin = o;
			extents = s;
			is_trigger = isT;
		}
		SColliderParams GetParams() const override {
			SColliderParams p;
			p.shape = SColliderShape::Box;
			p.origin = origin;
			// ★ extents 存的是【全尺寸】, Bullet 的 btBoxShape 要的是半长 -> 这里 *0.5f
			//   (旧代码是在 PhysicsSystem 里做 desc.halfExtents = coll->halfExtents * 0.5f,
			//    重构成 GetParams() 时把换算挪到组件层, 不能丢)
			p.extents = extents * 0.5f;
			return p;
		}
	};
	// ★ 反射注册 —— Inspector 要显示, 场景 json 要能反序列化
	SIX_REGISTER_CLASS_CREATABLE(SBoxCollider)
	inline bool _reg_SBoxCollider = []() {
		SIX_REGISTER_PROPERTY(SBoxCollider, extents, SReflectionType::Vec3)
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
		SColliderParams GetParams() const override {
			SColliderParams p;
			p.shape = SColliderShape::Sphere;
			p.origin = origin;
			p.radius = radius;
			return p;
		}
	};
	SIX_REGISTER_CLASS_CREATABLE(SSphereCollider)
	inline bool _reg_SSphereCollider = []() {
		SIX_REGISTER_PROPERTY(SSphereCollider, radius, SReflectionType::UFloat)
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
		SColliderParams GetParams() const override {
			SColliderParams p;
			p.shape = SColliderShape::Capsule;
			p.origin = origin;
			p.radius = radius;
			p.height = height;
			return p;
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
