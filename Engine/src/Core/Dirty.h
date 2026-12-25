#pragma once
#include "sixcore.h"

namespace Six {
	class SIXAPI SDirtyBase {
	public:
		// ★ 有虚函数就得有虚析构 —— 否则通过 SDirtyBase* 删除派生类是未定义行为
		virtual ~SDirtyBase() = default;
		bool IsDirty() const { return is_dirty; }
		void ClearDirty() { is_dirty = false; }
		// ★ virtual: SEntity 覆写它做"沿父链冒泡"(场景脏标)
		virtual void MarkDirty() { is_dirty = true; }
	protected:
		bool is_dirty = false;
	};
}