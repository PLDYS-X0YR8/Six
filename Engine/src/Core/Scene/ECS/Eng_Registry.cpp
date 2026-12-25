#include "spch.h"
#include "Eng_Registry.h"
#include "../TypeRegistry.h"
#include "component/Camera.h"
#include "component/Transform.h"
#include "component/RigidBody.h"
#include "component/Collider.h"
#include "component/Light.h"
#include "component/RenderRes.h"
#include "component/RenderInstanceableTag.h"
#include "component/AudioSource.h"
#include "system/Environment.h"
#include "system/PhysicsSystem.h"
#include "system/RenderSystem.h"
#include "system/ProcessClose.h"
#include "system/AudioSystem.h"
namespace Six {
	void Registry() {
		auto& reg = STypeRegistry::GetInstance();
		reg.RegisterComponentType("STransform",
			[](SEntity* e) -> SComponent* { return e->CreateComponent<STransform>(); },
			[](void* obj, const Json& attr) {
				auto* t = static_cast<STransform*>(obj);
				if (attr.contains("position")) t->position = JsonToVec3(attr["position"]);
				if (attr.contains("rotation")) t->rotation = JsonToQuatXYZW(attr["rotation"]);  // ★ (x,y,z,w)
				if (attr.contains("scale"))    t->scale = JsonToVec3(attr["scale"]);
			}, [](void* obj) -> Json {                                 // ← 新增
				auto* c = static_cast<STransform*>(obj);
				Json a = Json::object();
				a["position"] = Json::array({ c->position.x, c->position.y, c->position.z });
				a["rotation"] = Json::array({ c->rotation.x, c->rotation.y, c->rotation.z,c->rotation.w });
				a["scale"] = Json::array({ c->scale.x, c->scale.y, c->scale.z });
				return a;
				});
		reg.RegisterComponentType("SRigidBody",
			[](SEntity* e) -> SComponent* { return e->CreateComponent<SRigidBody>(); },
			[](void* obj, const Json& attr) {
				auto* b = static_cast<SRigidBody*>(obj);
				if (attr.contains("mass"))     b->mass = attr["mass"].get<float>();
				if (attr.contains("isStatic")) b->isStatic = attr["isStatic"].get<bool>();
				if (attr.contains("friction")) b->friction = attr["friction"].get<float>();
			}, [](void* obj) -> Json {                                 // ← 新增
				auto* c = static_cast<SRigidBody*>(obj);
				Json a = Json::object();
				a["mass"] = c->mass;
				a["isStatic"] = c->isStatic;
				a["friction"] = c->friction;
				return a;
				});
		// ★ 碰撞体组件 —— halfExtents 存【全尺寸】, 跟旧 SRigidBody::size 的数值一致
		reg.RegisterComponentType("SBoxCollider",
			[](SEntity* e) -> SComponent* { return e->CreateComponent<SBoxCollider>(); },
			[](void* obj, const Json& attr) {
				auto* c = static_cast<SBoxCollider*>(obj);
				if (attr.contains("halfExtents")) c->extents = JsonToVec3(attr["halfExtents"]);
				if (attr.contains("origin"))      c->origin = JsonToVec3(attr["origin"]);
				if (attr.contains("is_trigger"))  c->is_trigger = attr["is_trigger"].get<bool>();
			}, [](void* obj) -> Json {                                 // ← 新增
				auto* c = static_cast<SBoxCollider*>(obj);
				Json a = Json::object();
				a["halfExtents"] = Json::array({ c->extents.x, c->extents.y, c->extents.z });
				a["origin"] = Json::array({ c->origin.x, c->origin.y, c->origin.z });
				a["is_trigger"] = c->is_trigger;
				return a;
				});
		reg.RegisterComponentType("SSphereCollider",
			[](SEntity* e) -> SComponent* { return e->CreateComponent<SSphereCollider>(); },
			[](void* obj, const Json& attr) {
				auto* c = static_cast<SSphereCollider*>(obj);
				if (attr.contains("radius"))     c->radius = attr["radius"].get<float>();
				if (attr.contains("origin"))     c->origin = JsonToVec3(attr["origin"]);
				if (attr.contains("is_trigger")) c->is_trigger = attr["is_trigger"].get<bool>();
			}, [](void* obj) -> Json {                                 // ← 新增
				auto* c = static_cast<SSphereCollider*>(obj);
				Json a = Json::object();
				a["radius"] = c->radius;
				a["origin"] = Json::array({ c->origin.x, c->origin.y, c->origin.z});
				a["is_trigger"] = c->is_trigger;
				return a;
				});
		reg.RegisterComponentType("SCapsuleCollider",
			[](SEntity* e) -> SComponent* { return e->CreateComponent<SCapsuleCollider>(); },
			[](void* obj, const Json& attr) {
				auto* c = static_cast<SCapsuleCollider*>(obj);
				if (attr.contains("radius"))     c->radius = attr["radius"].get<float>();
				if (attr.contains("height"))     c->height = attr["height"].get<float>();
				if (attr.contains("origin"))     c->origin = JsonToVec3(attr["origin"]);
				if (attr.contains("is_trigger")) c->is_trigger = attr["is_trigger"].get<bool>();
			}, [](void* obj) -> Json {                                 // ← 新增
				auto* c = static_cast<SCapsuleCollider*>(obj);
				Json a = Json::object();
				a["radius"] = c->radius;
				a["height"] = c->height;
				a["origin"] = Json::array({ c->origin.x, c->origin.y, c->origin.z });
				a["is_trigger"] = c->is_trigger;
				return a;
				});
		reg.RegisterComponentType("SCamera",
			[](SEntity* e) -> SComponent* { return e->CreateComponent<SCamera>(); },
			[](void* obj, const Json& attr) {
				auto cam = static_cast<SCamera*>(obj);
				cam->is_main = attr.value("is_main", false);
				cam->is_orthographic = attr.value("is_orthographic", false);
				cam->nearPlane = attr.value("nearPlane", 0.1f);
				cam->farPlane = attr.value("farPlane", 1000.f);
				cam->foSize = attr.value("fov/size", 60.f);
			}, [](void* obj) -> Json {                                 // ← 新增
				auto* c = static_cast<SCamera*>(obj);
				Json a = Json::object();
				a["is_main"] = c->is_main;
				a["is_orthographic"] = c->is_orthographic;
				a["nearPlane"] = c->nearPlane;
				a["farPlane"] = c->farPlane;
				a["fov/size"] = c->foSize;
				return a;
				});
		// ★ 实例化标记组件(纯 tag, 没有可编辑字段)
		reg.RegisterComponentType("SRenderInstanceableTag",
			[](SEntity* e) -> SComponent* { return e->CreateComponent<SRenderInstanceableTag>(); },
			[](void*, const Json&) {}, [](void* obj) -> Json {
				Json a = Json::object();
				return a;
			});
		reg.RegisterComponentType("SDirLight",
			[](SEntity* e) -> SComponent* { return e->CreateComponent<SDirLight>(); },
			[](void* obj, const Json& attr) {
				auto* l = static_cast<SDirLight*>(obj);
				if (attr.contains("color"))     l->color = JsonToVec3(attr["color"]);
				if (attr.contains("intensity")) l->intensity = attr["intensity"].get<float>();
			}, [](void* obj) -> Json {                                 // ← 新增
				auto* c = static_cast<SDirLight*>(obj);
				Json a = Json::object();
				a["color"] = Json::array({ c->color.x, c->color.y, c->color.z });
				a["intensity"] = c->intensity;
				return a;
				});
		reg.RegisterComponentType("SAudioSource",
			[](SEntity* e) -> SComponent* { return e->CreateComponent<SAudioSource>(); },
			[](void* obj, const Json& attr) {
				auto* l = static_cast<SAudioSource*>(obj);
				if (attr.contains("path"))  l->source = SAssetsManager::GetInstance().LoadAsset(SPath((std::string)(attr["path"])));
			}, [](void* obj) -> Json {                                 // ← 新增
				auto* c = static_cast<SAudioSource*>(obj);
				Json a = Json::object();
				a["path"] = "";                                      // ★ 默认空串, 不能省
				if (c->source.IsValid()) {
					const SAsset* asset = SAssetsManager::GetInstance().GetAsset(c->source.uuid);
					if (asset) a["path"] = asset->GetSourcePath();
				}
				return a;
				});
		// ---------------- Systems ----------------
		reg.RegisterSystemType("SRenderSystem",
			[](SEntity* e) -> SSystem* { return e->CreateSystem<SRenderSystem>(); },
			[](void*, const Json&) {}, [](void* obj) -> Json { 
				Json a = Json::object();
				return a;
			});
		reg.RegisterSystemType("SPhysicsSystem",
			[](SEntity* e) -> SSystem* { return e->CreateSystem<SPhysicsSystem>(); },
			[](void*, const Json&) {}, [](void* obj) -> Json {
				Json a = Json::object();
				return a;
			});
		reg.RegisterSystemType("SEnvironment",
			[](SEntity* e) -> SSystem* { return e->CreateSystem<SEnvironment>(); },
			[](void* obj, const Json& attr) {
				auto* env = static_cast<SEnvironment*>(obj);
				if (attr.contains("sky")) env->SetSkyColor(JsonToVec3(attr["sky"]));
				if (attr.contains("ground"))    env->SetGroundColor(JsonToVec3(attr["ground"]));
				if (attr.contains("intensity")) env->SetIntensity(attr["intensity"].get<float>());
			}, [](void* obj) -> Json {                                 // ← 新增
				auto* c = static_cast<SEnvironment*>(obj);
				Json a = Json::object();
				a["sky"] = Json::array({ c->GetSkyColor().x, c->GetSkyColor().y, c->GetSkyColor().z});
				a["ground"] = Json::array({ c->GetGroundColor().x, c->GetGroundColor().y, c->GetGroundColor().z});
				a["intensity"] = c->GetIntensity();
				return a;
				});
		reg.RegisterSystemType("SAudioSystem",
			[](SEntity* e) -> SSystem* { return e->CreateSystem<SAudioSystem>(); },
			[](void*, const Json&) {}, [](void* obj) -> Json {
				Json a = Json::object();
				return a;
			});
	}
}