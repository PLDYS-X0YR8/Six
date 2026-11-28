#include "spch.h"
#include "Program.h"

namespace Six {
	// priority 300: 场景内的 Program 在 App(100)、Input(200) 之后收到事件
	SProgram::SProgram() : SEventTarget(300) {}
	SProgram::~SProgram() = default;
	bool SProgram::IsEnable() const { return m_enable; }
	void SProgram::SetEnable(bool enable) { m_enable = enable; }
	size_t SProgram::m_nextid = 0;
}
