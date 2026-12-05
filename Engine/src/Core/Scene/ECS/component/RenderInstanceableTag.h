#pragma once
#include "../../Component.h"

namespace Six {
	class SIXAPI SRenderInstanceableTag :public SComponent { //SRenderInstanceableTag
		SIX_COMPONENT(SRenderInstanceableTag)
	};
	// ★ 有隐式默认构造 -> 生成"新建实例"工厂
	//   (场景 json 的组件反序列化走 TypeRegistry, 这里的工厂给反射/工具用)
	SIX_REGISTER_CLASS_CREATABLE(SRenderInstanceableTag)
}