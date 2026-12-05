#pragma once
#include <SixEngine.h>

namespace SixEditor {
	enum class SEDialogType {
		None,
		Deleteing,
		ClearScene,
		ExitEditor
	};
	class SEContext {
	public:
		static SEContext& Get() {
			static SEContext con;
			return con;
		}
		Six::SEntity* selected = nullptr;
		Six::SEntity* pendingDeleteETT = nullptr;
		Six::SComponent* pendingDeleteComp = nullptr;
		Six::SProgram* pendingDeleteProg = nullptr;
		Six::SSystem* pendingDeleteSys = nullptr;
		Six::SEntity* renameing = nullptr;
		SEDialogType currentDialog = SEDialogType::None;
	private:
		SEContext() = default;
		~SEContext() = default;
		// 禁用拷贝
		SEContext(const SEContext&) = delete;
		SEContext& operator=(const SEContext&) = delete;
	};
}