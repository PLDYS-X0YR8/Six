#include "Edt_Registry.h"

namespace SixEditor {
	// ★ 探针组件的反射注册 —— inline 变量保证同一个二进制里只注册一次
	SIX_REGISTER_CLASS_CREATABLE(SReflProbe)
	inline bool _reg_SReflProbe = []() {
		SReflProbe::RegisterReflection();
		return true;
	}();

	void Registry() {
		auto& reg = Six::STypeRegistry::GetInstance();
		reg.RegisterSystemType(
			"FPSPrint",
			[](Six::SEntity* e) -> Six::SSystem* { return e->CreateSystem<FPSPrint>(); },
			[](void* obj, const Six::Json& attr) {

			},
			[](void* obj) -> Six::Json {
				Six::Json a = Six::Json::object();
				return a;
			}
		);
		reg.RegisterProgramType(
			"PlayerController",
			[](Six::SEntity* e) -> Six::SProgram* { return e->CreateProgram<PlayerController>(); },
			[](void* obj, const Six::Json& attr) {
				auto* p = static_cast<PlayerController*>(obj);
				if (attr.contains("speed")) p->speed = attr["speed"].get<float>();
				if (attr.contains("sensitivity")) p->sensitivity = attr["sensitivity"].get<float>();
			},
			[](void* obj) -> Six::Json {
				auto* p = static_cast<PlayerController*>(obj);
				Six::Json a = Six::Json::object();
				a["speed"] = p->speed;
				a["sensitivity"] = p->sensitivity;
				return a;
			}
		);
		reg.RegisterProgramType(
			"YSpin",
			[](Six::SEntity* e) -> Six::SProgram* { return e->CreateProgram<YSpin>(); },
			[](void* obj, const Six::Json& attr) {
				auto* p = static_cast<YSpin*>(obj);
				if (attr.contains("speed")) p->speed = attr["speed"].get<float>();
			},
			[](void* obj) -> Six::Json {
				auto* p = static_cast<YSpin*>(obj);
				Six::Json a = Six::Json::object();
				a["speed"] = p->speed;
				return a;
			}
		);
		// ★ 临时探针 System —— 验证 Inspector 的 Enum/Vector/Dict/Func 四种形态
		reg.RegisterSystemType(
			"SReflProbe",
			[](Six::SEntity* e) -> Six::SSystem* { return e->CreateSystem<SReflProbe>(); },
			[](void* obj, const Six::Json& attr) {

			},
			[](void* obj) -> Six::Json {
				Six::Json a = Six::Json::object();
				return a;
			}
		);
	}
}
