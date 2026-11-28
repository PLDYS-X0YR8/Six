#include "spch.h"
#include "TypeRegistry.h"

namespace Six {
	void STypeRegistry::RegisterComponentType(const std::string& name, SComponentFactory f, SAttrApplier a) {
		m_ComponentTypes[name] = { f, a };
	}
	void STypeRegistry::RegisterProgramType(const std::string& name, SProgramFactory f, SAttrApplier a) {
		m_ProgramTypes[name] = { f, a };
	}
	void STypeRegistry::RegisterSystemType(const std::string& name, SSystemFactory f, SAttrApplier a) {
		m_SystemTypes[name] = { f, a };
	}
	const SComponentTypeDesc* STypeRegistry::FindComponentType(const std::string& name) {
		auto it = m_ComponentTypes.find(name);
		if (it != m_ComponentTypes.end()) {
			return &it->second;
		}
		return nullptr;
	}
	const SProgramTypeDesc* STypeRegistry::FindProgramType(const std::string& name) {
		auto it = m_ProgramTypes.find(name);
		if (it != m_ProgramTypes.end()) {
			return &it->second;
		}
		return nullptr;
	}
	const SSystemTypeDesc* STypeRegistry::FindSystemType(const std::string& name) {
		auto it = m_SystemTypes.find(name);
		if (it != m_SystemTypes.end()) {
			return &it->second;
		}
		return nullptr;
	}
}