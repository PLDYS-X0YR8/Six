#pragma once
#include "spch.h"
#include "Core/Assets/Json.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace Six {
	class SEntity;
	class SComponent;
	class SProgram;
	class SSystem;
	using SAttrApplier = std::function<void(void* obj, const Json& attr)>;
	using SAttrCapturer = std::function<Json(void* obj)>;
	using SComponentFactory = std::function<SComponent* (SEntity*)>;
	using SProgramFactory = std::function<SProgram* (SEntity*)>;
	using SSystemFactory = std::function<SSystem* (SEntity*)>;
	struct SComponentTypeDesc { SComponentFactory factory; SAttrApplier apply;SAttrCapturer capturer; };
	struct SProgramTypeDesc { SProgramFactory   factory; SAttrApplier apply;SAttrCapturer capturer;};
	struct SSystemTypeDesc { SSystemFactory    factory; SAttrApplier apply;SAttrCapturer capturer;};
	inline glm::vec3 JsonToVec3(const Json& j) {
		if (!j.is_array() || j.size() < 3) return glm::vec3(0.f);
		return glm::vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
	}
	inline glm::quat JsonToQuatXYZW(const Json& j) {
		if (!j.is_array() || j.size() < 4) return glm::quat(1.f, 0.f, 0.f, 0.f);
		return glm::quat(j[3].get<float>(), j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
	}
	class SIXAPI STypeRegistry {
	public:
		static STypeRegistry& GetInstance() {
			static STypeRegistry instance;
			return instance;
		}

		void RegisterComponentType(const std::string& name, SComponentFactory f, SAttrApplier a,SAttrCapturer c);
		void RegisterProgramType(const std::string& name, SProgramFactory   f, SAttrApplier a, SAttrCapturer c);
		void RegisterSystemType(const std::string& name, SSystemFactory    f, SAttrApplier a, SAttrCapturer c);
		const SComponentTypeDesc* FindComponentType(const std::string& name);
		const SProgramTypeDesc* FindProgramType(const std::string& name);
		const SSystemTypeDesc* FindSystemType(const std::string& name);
		std::unordered_map<std::string, SComponentTypeDesc> GetAllComponentTypes() const { return m_ComponentTypes; }
		std::unordered_map<std::string, SProgramTypeDesc> GetAllProgramTypes() const { return m_ProgramTypes; }
		std::unordered_map<std::string, SSystemTypeDesc> GetAllSystemTypes() const { return m_SystemTypes; }
		std::unordered_map<std::string, SComponentTypeDesc> GetAllComponentTypes() { return m_ComponentTypes; }
		std::unordered_map<std::string, SProgramTypeDesc> GetAllProgramTypes() { return m_ProgramTypes; }
		std::unordered_map<std::string, SSystemTypeDesc> GetAllSystemTypes() { return m_SystemTypes; }
	private:
		std::unordered_map<std::string, SComponentTypeDesc> m_ComponentTypes;
		std::unordered_map<std::string, SProgramTypeDesc>   m_ProgramTypes;
		std::unordered_map<std::string, SSystemTypeDesc>    m_SystemTypes;
	};
}