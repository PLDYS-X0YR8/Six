#pragma once
#include "spch.h"
#include <typeinfo>

namespace Six {
	enum class SReflectionType {
		Bool, Char, UChar, String,
		Int8, Int16, Int32, Int64,
		UInt8, UInt16, UInt32, UInt64,
		Float, Double, UFloat, UDouble,// clamp
		Vec2, Vec3, Vec4, Quat, Mat4,
		Color,
		Asset,
		Unknown
	};
	enum class SReflectionAttrType {
		Value,
		Vector,
		Dict,
		Enum,
		Func
	};
	struct SIXAPI SPropertyDesc {
		std::string name;
		SReflectionType type;
		SReflectionAttrType attrType;
		size_t offset;

		// ★ 引用通道: Asset 这类"非内联值"(shared_ptr)不能靠 offset 拷贝,
		//   必须走 getter/setter。
		//   getRef(obj)      -> 指向成员本身的指针
		//   setRef(obj, &新值) -> 写回
		std::function<void*(void*)> getRef;
		std::function<void(void*, const void*)> setRef;
		// ★ 成员的实际 C++ 类型(Inspector 靠它决定画什么控件)
		const std::type_info* valueType = nullptr;

		std::vector<std::string> enumNames;
		std::string tooltip;
	};
	struct SIXAPI SClassDesc {
		std::string name;
		std::function<void* ()> createFunc;  // 创建实例(可为空)
		std::vector<SPropertyDesc> properties; // 所有暴露的成员变量
	};
	class SIXAPI SReflectionRegistry {
	public:
		// ★ 幂等 + 合并: 属性可能已经被 REGISTER_PROPERTY 加好了,
		//   这里【绝不能】整体覆盖, 否则属性会被清空。
		void Register(const std::string& name, const SClassDesc& desc) {
			auto& slot = m_registry[name];
			if (slot.name.empty()) slot.name = desc.name;
			if (!slot.createFunc && desc.createFunc) slot.createFunc = desc.createFunc;
		}
		// ★ 找不到就建一个空的:
		//   这样 REGISTER_PROPERTY 不依赖"REGISTER_CLASS 一定先跑"的跨 TU 初始化顺序
		//   (跨 TU 静态初始化顺序是 unspecified 的)
		SClassDesc* FindOrCreate(const std::string& name) {
			auto it = m_registry.find(name);
			if (it == m_registry.end()) {
				SClassDesc d;
				d.name = name;
				it = m_registry.emplace(name, std::move(d)).first;
			}
			return &it->second;
		}
		// ★ 按名字去重地加一个属性。
		//   跨 DLL 时同一个类会被注册【多次】: inline 变量只在同一个链接产物内合并,
		//   Engine.dll 和 Editor.exe 各有一份 g_XRegistrar / _reg_X,
		//   而它们往的是同一张全局表 -> 不去重的话属性会重复 N 遍。
		void AddProperty(const std::string& cls, SPropertyDesc prop) {
			SClassDesc* d = FindOrCreate(cls);
			for (const auto& p : d->properties) {
				if (p.name == prop.name) return;   // ★ 幂等: 已注册过就跳过
			}
			d->properties.push_back(std::move(prop));
		}
		const SClassDesc* Find(const std::string& name) const{
			auto it = m_registry.find(name);
			return it != m_registry.end() ? &it->second : nullptr;
		}
		SClassDesc* Find(const std::string& name) {
			auto it = m_registry.find(name);
			return it != m_registry.end() ? &it->second : nullptr;
		}
	private:
		std::unordered_map<std::string, SClassDesc> m_registry;
	};

	SIXAPI SReflectionRegistry& SGetRR();
}

// ★ REGISTER_CLASS: 只登记类型, 不生成"新建实例"工厂。
//   有些类没有默认构造(SRenderRes 只有 (shared_ptr<SMesh>, shared_ptr<SMaterial>)),
//   new ClassName() 编不过; 这类类型本来也不该出现在 "Add Component" 列表里
//   (没有 mesh 的渲染资源是废数据)。
#define REGISTER_CLASS(ClassName) \
    struct ClassName##Registrar { \
        ClassName##Registrar() { \
            Six::SClassDesc desc; \
            desc.name = #ClassName; \
            Six::SGetRR().Register(#ClassName, desc); \
        } \
    }; \
    /* ★ inline 而不是 static: */ \
    /*   static = internal linkage -> 每个 include 它的 TU 各一份 -> */ \
    /*   每个 TU 的静态初始化都注册一次 -> 属性要么被清空, 要么重复 N 遍 */ \
    /*   (取决于跨 TU 静态初始化顺序, 那是 unspecified 的) */ \
    inline ClassName##Registrar g_##ClassName##Registrar{};

// ★ REGISTER_CLASS_CREATABLE: 额外生成"新建实例"工厂(要求类有默认构造)
#define REGISTER_CLASS_CREATABLE(ClassName) \
    struct ClassName##Registrar { \
        ClassName##Registrar() { \
            Six::SClassDesc desc; \
            desc.name = #ClassName; \
            desc.createFunc = []() { return new ClassName(); }; \
            Six::SGetRR().Register(#ClassName, desc); \
        } \
    }; \
    inline ClassName##Registrar g_##ClassName##Registrar{};

// ★ 内联值(offset 通道)的属性注册。
//   偏移用【真实对象】算, 不用 offsetof:
//     offsetof 要求 standard-layout 类, 而 SComponent/SProgram/SSystem 都有虚函数
//     -> 所有派生类都非 standard-layout, offsetof 严格说是 UB
//     (MSVC 实践正确, Clang 会 -Winvalid-offsetof 警告);
//     而且 offsetof(SDirLight, intensity) 取的还是【基类】成员, 标准上也不保证。
//   ★ 用裸 {} 块而不是 do{}while(0): 调用处可以不加分号(保持原有写法)
#define REGISTER_PROPERTY(ClassName, PropertyName, RefType) \
    { \
        static const ClassName _probe{}; \
        Six::SGetRR().AddProperty(#ClassName, { \
            #PropertyName, RefType, Six::SReflectionAttrType::Value, \
            (size_t)((const char*)&_probe.PropertyName - (const char*)&_probe), \
            nullptr, nullptr, &typeid(decltype(_probe.PropertyName)), {}, {} }); \
    }

// ★ 引用通道(Asset 等非内联值)的属性注册 —— 必须在【类内】展开。
//   类内的 lambda 才有 private 访问权(命名空间作用域的 lambda 访问不到 private)。
//   getRef(obj) 返回指向成员本身的指针; setRef(obj, &新值) 写回。
#define REGISTER_PROPERTY_REF(ClassName, PropertyName, RefType) \
    Six::SGetRR().AddProperty(#ClassName, { \
        #PropertyName, RefType, Six::SReflectionAttrType::Func, 0, \
        [](void* self) -> void* { \
            return static_cast<void*>(&static_cast<ClassName*>(self)->PropertyName); }, \
        [](void* self, const void* v) { \
            static_cast<ClassName*>(self)->PropertyName = \
                *static_cast<const decltype(static_cast<ClassName*>(nullptr)->PropertyName)*>(v); }, \
        &typeid(decltype(static_cast<ClassName*>(nullptr)->PropertyName)), {}, {} });
