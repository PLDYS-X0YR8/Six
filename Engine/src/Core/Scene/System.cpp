#include "spch.h"
#include "System.h"

namespace Six {
	// priority 300: 场景内的 System 在 App(100)、Input(200) 之后收到事件
	SSystem::SSystem() : SEventTarget(300) {}
	SSystem::~SSystem() = default;
	bool SSystem::IsEnable() const { return m_enable; }
	void SSystem::SetEnable(bool enable) { m_enable = enable; }
	size_t SSystem::m_nextid = 0;
}
