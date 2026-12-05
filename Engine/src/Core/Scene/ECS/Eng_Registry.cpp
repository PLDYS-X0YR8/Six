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
            });
        reg.RegisterComponentType("SRigidBody",
            [](SEntity* e) -> SComponent* { return e->CreateComponent<SRigidBody>(); },
            [](void* obj, const Json& attr) {
                auto* b = static_cast<SRigidBody*>(obj);
                if (attr.contains("mass"))     b->mass = attr["mass"].get<float>();
                if (attr.contains("isStatic")) b->isStatic = attr["isStatic"].get<bool>();
                if (attr.contains("friction")) b->friction = attr["friction"].get<float>();
            });
        // ★ 碰撞体组件 —— halfExtents 存【全尺寸】, 跟旧 SRigidBody::size 的数值一致
        reg.RegisterComponentType("SBoxCollider",
            [](SEntity* e) -> SComponent* { return e->CreateComponent<SBoxCollider>(); },
            [](void* obj, const Json& attr) {
                auto* c = static_cast<SBoxCollider*>(obj);
                if (attr.contains("halfExtents")) c->halfExtents = JsonToVec3(attr["halfExtents"]);
                if (attr.contains("origin"))      c->origin = JsonToVec3(attr["origin"]);
                if (attr.contains("is_trigger"))  c->is_trigger = attr["is_trigger"].get<bool>();
            });
        reg.RegisterComponentType("SSphereCollider",
            [](SEntity* e) -> SComponent* { return e->CreateComponent<SSphereCollider>(); },
            [](void* obj, const Json& attr) {
                auto* c = static_cast<SSphereCollider*>(obj);
                if (attr.contains("radius"))     c->radius = attr["radius"].get<float>();
                if (attr.contains("origin"))     c->origin = JsonToVec3(attr["origin"]);
                if (attr.contains("is_trigger")) c->is_trigger = attr["is_trigger"].get<bool>();
            });
        reg.RegisterComponentType("SCapsuleCollider",
            [](SEntity* e) -> SComponent* { return e->CreateComponent<SCapsuleCollider>(); },
            [](void* obj, const Json& attr) {
                auto* c = static_cast<SCapsuleCollider*>(obj);
                if (attr.contains("radius"))     c->radius = attr["radius"].get<float>();
                if (attr.contains("height"))     c->height = attr["height"].get<float>();
                if (attr.contains("origin"))     c->origin = JsonToVec3(attr["origin"]);
                if (attr.contains("is_trigger")) c->is_trigger = attr["is_trigger"].get<bool>();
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
            });
        // ★ 实例化标记组件(纯 tag, 没有可编辑字段)
        reg.RegisterComponentType("SRenderInstanceableTag",
            [](SEntity* e) -> SComponent* { return e->CreateComponent<SRenderInstanceableTag>(); },
            [](void*, const Json&) {});
        reg.RegisterComponentType("SDirLight",
            [](SEntity* e) -> SComponent* { return e->CreateComponent<SDirLight>(); },
            [](void* obj, const Json& attr) {
                auto* l = static_cast<SDirLight*>(obj);
                if (attr.contains("dir"))       l->dir = JsonToVec3(attr["dir"]);
                if (attr.contains("color"))     l->color = JsonToVec3(attr["color"]);
                if (attr.contains("intensity")) l->intensity = attr["intensity"].get<float>();
            });
        reg.RegisterComponentType("SAudioSource",
            [](SEntity* e) -> SComponent* { return e->CreateComponent<SAudioSource>(); },
            [](void* obj, const Json& attr) {
                auto* l = static_cast<SAudioSource*>(obj);
                if (attr.contains("path"))  l->source = SAssetsManager::GetInstance().LoadAsset(SPath((std::string)(attr["path"])));
            });
        // ---------------- Systems ----------------
        reg.RegisterSystemType("SRenderSystem",
            [](SEntity* e) -> SSystem* { return e->CreateSystem<SRenderSystem>(); },
            [](void*, const Json&) {});
        reg.RegisterSystemType("SPhysicsSystem",
            [](SEntity* e) -> SSystem* { return e->CreateSystem<SPhysicsSystem>(); },
            [](void*, const Json&) {});
        reg.RegisterSystemType("SEnvironment",
            [](SEntity* e) -> SSystem* { return e->CreateSystem<SEnvironment>(); },
            [](void* obj, const Json& attr) {
                auto* env = static_cast<SEnvironment*>(obj);
                if (attr.contains("sky")) env->SetSkyColor(JsonToVec3(attr["sky"]));
                if (attr.contains("ground"))    env->SetGroundColor(JsonToVec3(attr["ground"]));
                if (attr.contains("intensity")) env->SetIntensity(attr["intensity"].get<float>());
            });
        reg.RegisterSystemType("SAudioSystem",
            [](SEntity* e) -> SSystem* { return e->CreateSystem<SAudioSystem>(); },
            [](void*, const Json&) {});
    }
}