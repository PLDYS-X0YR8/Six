#pragma once
#include "sixcore.h"

namespace Six {
	class SIXAPI SDirtyBase {
	public:
		bool IsDirty() const { return is_dirty; }
		void ClearDirty() { is_dirty = false; }
		void MarkDirty() { is_dirty = true; }
	protected:
		bool is_dirty = false;
	};
}