#include "Edt_Registry.h"

namespace SixEditor {
	void Registry() {
		auto& reg = Six::STypeRegistry::GetInstance();
		reg.RegisterSystemType(
			"FPSPrint",
			[](Six::SEntity* e) -> Six::SSystem* { return e->CreateSystem<FPSPrint>(); },
			[](void* obj, const Six::Json& attr) {

			}
		);
		reg.RegisterProgramType(
			"PlayerController",
			[](Six::SEntity* e) -> Six::SProgram* { return e->CreateProgram<PlayerController>(); },
			[](void* obj, const Six::Json& attr) {
				auto* p = static_cast<PlayerController*>(obj);
				if (attr.contains("speed")) p->speed = attr["speed"].get<float>();
				if (attr.contains("sensitivity")) p->sensitivity = attr["sensitivity"].get<float>();
			}
		);
		reg.RegisterProgramType(
			"YSpin",
			[](Six::SEntity* e) -> Six::SProgram* { return e->CreateProgram<YSpin>(); },
			[](void* obj, const Six::Json& attr) {
				auto* p = static_cast<YSpin*>(obj);
				if (attr.contains("speed")) p->speed = attr["speed"].get<float>();
			}
		);
	}
}