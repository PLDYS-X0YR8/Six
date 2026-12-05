#pragma once
#include <imgui.h>
namespace SixEditor {
	bool ShowConfirmDialog(const char* popupId, const char* title, const char* message, const char* okText = "OK", const char* cancelText = "Cancel");
}
