#pragma once
#include "KeyCodes.h"
#include "MouseButtons.h"
#include "SignalData.h"

namespace Six{
	enum class SButtonType { Keyboard, Mouse };
	struct SIXAPI SCodeButton {
		int code = 0;
		SButtonType type;
		SCodeButton() :code(0), type(SButtonType::Keyboard){}
		SCodeButton(SKeyCodes keycode) :code(static_cast<int>(keycode)), type(SButtonType::Keyboard){}
		SCodeButton(SMouseButton mousebutton) :code(static_cast<int>(mousebutton)), type(SButtonType::Mouse){}
		// ★ 实现体在 Input.cpp —— 这个头看不到完整的 SInput:
		//   AllDefines.h -> Event.h -> Input.h -> Event.h 是环, 在这里调 SInput::Get() 编不过
		bool IsPressed() const;
	};
}