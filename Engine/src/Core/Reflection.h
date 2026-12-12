#pragma once
#include "spch.h"
#include "Assets/AssetsManager.h"   // SAsset / SAssetsHandle / SAssetsManager
#include <typeinfo>
#include <map>
#include <tuple>
#include <type_traits>
#include <iterator>
#include <cstddef>

namespace Six {
	// ★ 反射探针标志。
	//   SIX_REGISTER_PROPERTY / SIX_REGISTER_PROPERTY_AS 为了算属性偏移, 会造一个
	//   `static const ClassName _probe{}` —— 那是【真构造】一个对象。
	//   而 SSystem/SComponent/SProgram 的构造会【构造即注册进全局事件总线】,
	//   于是每个注册了反射属性的类都会往总线里塞一个 m_owner==nullptr 的
	//   "僵尸 target": 它会收到所有事件, 哪个 OnEvent 没判空 owner 就直接空指针崩。
	//   -> 造探针期间置位本标志, SEventTarget 构造时看到它就跳过注册。
	inline bool g_buildingReflectionProbe = false;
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
		Value,   // 内联值: 用 offset 定位
		Ref,     // 引用值: 用 getRef 拿成员地址(私有成员 / 非内联值)
		Vector,  // 数组形态
		Dict,    // 键值形态(key 固定 string)
		Enum,    // 枚举形态
		Func     // 可调用属性: 有参数
	};

	// ★ C++ 类型 -> SReflectionType 的映射。
	//   只映射基础类型 —— glm 那些(Quat/Vec3)留在 Unknown,
	//   需要时在注册宏里显式给 SReflectionType(见 SIX_REGISTER_VECTOR_PROPERTY)。
	template <typename T> struct SReflectionTypeOf {
		static constexpr SReflectionType value = SReflectionType::Unknown;
	};
	template <> struct SReflectionTypeOf<bool>                { static constexpr SReflectionType value = SReflectionType::Bool; };
	template <> struct SReflectionTypeOf<char>                { static constexpr SReflectionType value = SReflectionType::Char; };
	template <> struct SReflectionTypeOf<unsigned char>       { static constexpr SReflectionType value = SReflectionType::UChar; };
	template <> struct SReflectionTypeOf<short>               { static constexpr SReflectionType value = SReflectionType::Int16; };
	template <> struct SReflectionTypeOf<unsigned short>      { static constexpr SReflectionType value = SReflectionType::UInt16; };
	template <> struct SReflectionTypeOf<int>                 { static constexpr SReflectionType value = SReflectionType::Int32; };
	template <> struct SReflectionTypeOf<unsigned int>        { static constexpr SReflectionType value = SReflectionType::UInt32; };
	template <> struct SReflectionTypeOf<long long>           { static constexpr SReflectionType value = SReflectionType::Int64; };
	template <> struct SReflectionTypeOf<unsigned long long>  { static constexpr SReflectionType value = SReflectionType::UInt64; };
	template <> struct SReflectionTypeOf<float>               { static constexpr SReflectionType value = SReflectionType::Float; };
	template <> struct SReflectionTypeOf<double>              { static constexpr SReflectionType value = SReflectionType::Double; };
	template <> struct SReflectionTypeOf<std::string>         { static constexpr SReflectionType value = SReflectionType::String; };

	// ★ 函数型属性的参数描述
	struct SFuncArgDesc {
		std::string name;
		SReflectionType type = SReflectionType::Unknown;
	};

	// ★ 容器形态的额外操作 —— 只有 Enum/Vector/Dict/Func 才 new 这一个。
	//   基础类型(内联值)containerOps 保持 nullptr, 省掉一次堆分配。
	struct SPropertyContainerOps {
		// ---------- Enum ----------
		std::vector<std::string> enumNames;   // 显示名
		std::vector<int>         enumValues;  // 与 enumNames 一一对应
		//                                            不填则默认 0,1,2...(要求枚举值连续)
		std::function<int(void*)>       getEnumValue = nullptr;  // 读当前值
		std::function<void(void*, int)> setEnumValue = nullptr;  // 写回(由 int 转成枚举)

		// ---------- Vector ----------
		const std::type_info* elemType = nullptr;   // 元素类型
		std::function<size_t(void*)>       getCount   = nullptr;
		std::function<void*(void*, size_t)> getElemAt  = nullptr;  // 第 i 个元素的地址
		std::function<void(void*, size_t, const void*)> setElemAt = nullptr;
		std::function<void(void*)>          addElem    = nullptr;  // emplace_back
		std::function<void(void*, size_t)>  removeElem = nullptr;  // erase(begin()+i)

		// ---------- Dict ----------
		std::function<size_t(void*)>       getKeyCount = nullptr;
		std::function<void*(void*, size_t)> getKeyAt    = nullptr;  // -> const std::string*
		std::function<void*(void*, size_t)> getValAt    = nullptr;
		std::function<void(void*, const char*, const void*)> setValAt = nullptr; // 按 key 写 value
		std::function<void(void*, const char*)> addKey    = nullptr;  // 新增(默认构造 value)
		std::function<void(void*, const char*)> removeKey = nullptr;

		// ---------- Func ----------
		std::vector<SFuncArgDesc> funcArgs;                 // 参数列表
		std::function<void(void*, void**)> invoke = nullptr; // (obj, 每个参数的地址)
	};

	// ============================================================
	//  资产承载方式识别 —— "怎么从一个成员里拿到它指向的 SAsset"
	// ============================================================
	//   Inspector 要显示"这个字段引用了哪个资产文件", 但资产的承载方式有三种:
	//     1) SAssetsHandle       —— 只存 uuid (SAudioSource::source)
	//     2) std::shared_ptr<U>  —— U 派生自 SAsset (SRenderRes::m_mesh)
	//     3) U*                  —— 裸指针, U 派生自 SAsset
	//   ★ 以前是在 Editor 侧枚举具体类型, 结果 SAssetsHandle 那种漏了 ——
	//     Inspector 匹配不上就静默落到 "(none)", 看着像"没有资产",
	//     其实是"不认识这个类型"。现在下沉到反射层: 注册时自动生成回调。
	using SAssetGetter = std::function<const SAsset*(void*)>;

	// shared_ptr 的 element_type —— 不是 shared_ptr 时是 void
	template <typename T> struct SSharedPtrTraits { using element_type = void; };
	template <typename U> struct SSharedPtrTraits<std::shared_ptr<U>> { using element_type = U; };

	// ★ "U 是不是 SAsset 或它的派生类"
	//   ★ is_base_of 的参数顺序是 <Base, Derived> —— 基类在前!
	//     写成 is_base_of_v<U, SAsset> 等于问"U 是不是 SAsset 的基类" -> 永远 false
	//     -> shared_ptr<SMesh> 认不出来 -> Inspector 显示 "(unsupported)"。
	//   ★ 还要额外判 is_same —— std::is_base_of_v<SAsset, SAsset> 也是【false】!
	//     (标准规定: 同类型不算继承) —— 少了这一条, shared_ptr<SAsset> /
	//     SAsset* 这种"直接指基类"的写法就认不出来, 又变成静默降级。
	template <typename U, typename Base>
	inline constexpr bool SIsDerivedFrom =
		std::is_base_of_v<Base, U> || std::is_same_v<U, Base>;

	// ★ 资产的承载方式 —— 主模板 = 不认识
	template <typename T, typename Enable = void>
	struct SAssetCarrier {
		static constexpr bool supported = false;
		static const SAsset* Extract(void*) { return nullptr; }
	};
	// 1) SAssetsHandle —— 只有 uuid, 要去 SAssetsManager 查
	template <typename T>
	struct SAssetCarrier<T, std::enable_if_t<std::is_same_v<std::decay_t<T>, SAssetsHandle>>> {
		static constexpr bool supported = true;
		static const SAsset* Extract(void* member) {
			const auto* h = static_cast<const std::decay_t<T>*>(member);
			if (!h->IsValid()) return nullptr;
			return SAssetsManager::GetInstance().GetAsset(h->uuid);
		}
	};
	// 2) shared_ptr<U> —— U 是 SAsset 或其派生类
	//    element_type 是 void 时 is_base_of_v<void, SAsset> == false, 自动排除
	template <typename T>
	struct SAssetCarrier<T, std::enable_if_t<
		SIsDerivedFrom<typename SSharedPtrTraits<std::decay_t<T>>::element_type, SAsset>>> {
		static constexpr bool supported = true;
		static const SAsset* Extract(void* member) {
			return static_cast<const std::decay_t<T>*>(member)->get();
		}
	};
	// 3) 裸指针 U* —— U 是 SAsset 或其派生类
	template <typename T>
	struct SAssetCarrier<T, std::enable_if_t<
		std::is_pointer_v<std::decay_t<T>> &&
		SIsDerivedFrom<std::remove_pointer_t<std::decay_t<T>>, SAsset>>> {
		static constexpr bool supported = true;
		static const SAsset* Extract(void* member) {
			return static_cast<const std::decay_t<T>*>(member);
		}
	};

	struct SPropertyDesc {
		std::string name; // 建议换成 const char* 或 string_view
		SReflectionType type = SReflectionType::Unknown;
		SReflectionAttrType attrType = SReflectionAttrType::Value;
		size_t offset = 0;

		std::function<void* (void*)> getRef = nullptr;
		std::function<void(void*, const void*)> setRef = nullptr;
		const std::type_info* valueType = nullptr;
		// ★ 从成员里取出它指向的资产 —— 认得出承载方式时才有, 否则是 nullptr。
		//   Inspector 靠它显示资产路径, 不用在 Editor 侧枚举具体类型。
		//   (getAsset == nullptr && type == Asset = "这个承载方式还没支持")
		SAssetGetter getAsset = nullptr;
		std::string tooltip;

		// 如果是基础类型，这个指针是 nullptr，直接省下几百字节！
		// 只有 Array/Dict/Func/Enum 才去 new 这个结构体。
		std::unique_ptr<SPropertyContainerOps> containerOps = nullptr;

		// ★ 构造函数: 打破聚合初始化的【位置依赖】——
		//   字段一多, 宏里的 { a, b, c, d, ... } 漏一个就静默错位
		//   (类型判断错 -> 又变成 "(none)", 甚至读错内存)。
		SPropertyDesc() = default;
		SPropertyDesc(std::string n, SReflectionType t, SReflectionAttrType a, size_t off)
			: name(std::move(n)), type(t), attrType(a), offset(off) {}
		SPropertyDesc(const SPropertyDesc&) = delete;
		SPropertyDesc& operator=(const SPropertyDesc&) = delete;
		SPropertyDesc(SPropertyDesc&&) = default;
		SPropertyDesc& operator=(SPropertyDesc&&) = default;
	};
	struct SIXAPI SClassDesc {
		std::string name;
		std::function<void* ()> createFunc;  // 创建实例(可为空)
		std::vector<SPropertyDesc> properties; // 所有暴露的成员变量

		// ★ 同上: properties 里是不可拷贝的 SPropertyDesc,
		//   dllexport 会强制生成 SClassDesc 的拷贝赋值 -> 必须显式 delete。
		SClassDesc() = default;
		SClassDesc(const SClassDesc&) = delete;
		SClassDesc& operator=(const SClassDesc&) = delete;
		SClassDesc(SClassDesc&&) = default;
		SClassDesc& operator=(SClassDesc&&) = default;
	};
	class SIXAPI SReflectionRegistry {
	public:
		// ★ 幂等 + 合并: 属性可能已经被 SIX_REGISTER_PROPERTY 加好了,
		//   这里【绝不能】整体覆盖, 否则属性会被清空。
		void Register(const std::string& name, const SClassDesc& desc) {
			auto& slot = m_registry[name];
			if (slot.name.empty()) slot.name = desc.name;
			if (!slot.createFunc && desc.createFunc) slot.createFunc = desc.createFunc;
		}
		// ★ 找不到就建一个空的:
		//   这样 SIX_REGISTER_PROPERTY 不依赖"SIX_REGISTER_CLASS 一定先跑"的跨 TU 初始化顺序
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
		//   而它们往的是【同一张】全局表 -> 不去重的话属性会重复 N 遍。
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

		// ★ 单例, 从不拷贝 —— 但 dllexport 会强制生成拷贝赋值, 必须显式 delete。
		SReflectionRegistry() = default;
		SReflectionRegistry(const SReflectionRegistry&) = delete;
		SReflectionRegistry& operator=(const SReflectionRegistry&) = delete;
		SReflectionRegistry(SReflectionRegistry&&) = default;
		SReflectionRegistry& operator=(SReflectionRegistry&&) = default;
	private:
		std::unordered_map<std::string, SClassDesc> m_registry;
	};

	SIXAPI SReflectionRegistry& SGetRR();

	// ============================================================
	//  属性构造 helper —— 注册宏用。
	//  getRef/setRef 都必须收 lambda 而不是成员名:
	//  只有在【类内】展开的 lambda 才拿得到 private 成员。
	// ============================================================

	// ★ 引用通道属性
	//   MemberType = 成员的 C++ 类型 —— 用来自动生成 getAsset 回调。
	//   认得出是资产承载方式(SAssetsHandle / shared_ptr<U> / U*)就给, 认不出留 nullptr,
	//   Inspector 据此区分"这个属性不是资产"和"资产的承载方式还没支持"。
	template <typename ClassName, typename MemberType>
	SPropertyDesc MakeRefProp(const char* name, SReflectionType type,
		std::function<void*(void*)> getRef,
		std::function<void(void*, const void*)> setRef,
		const std::type_info* valueType) {
		SPropertyDesc d{name, type, SReflectionAttrType::Ref, 0};
		d.getRef = std::move(getRef);
		d.setRef = std::move(setRef);
		d.valueType = valueType;
		if constexpr (SAssetCarrier<MemberType>::supported)
			d.getAsset = &SAssetCarrier<MemberType>::Extract;
		return d;
	}

	// ★ 把 "A|B|C" 拆成名字列表。
	//   宏里不能直接写 {"A","B"} —— 花括号【不】保护逗号, 预处理器会把它
	//   拆成多个宏参数 -> 编译错误。所以约定用 '|' 分隔。
	inline std::vector<std::string> SplitEnumNames(const char* names) {
		std::vector<std::string> out;
		std::string cur;
		for (const char* p = names; *p; ++p) {
			if (*p == '|') { out.push_back(cur); cur.clear(); }
			else cur.push_back(*p);
		}
		out.push_back(cur);
		return out;
	}

	// ★ 枚举形态属性
	template <typename ClassName, typename EnumType>
	SPropertyDesc MakeEnumProp(const char* name,
		const std::vector<std::string>& names,
		std::function<void*(void*)> getRef,
		std::function<void(void*, const void*)> setRef) {		SPropertyDesc d{name, SReflectionType::Int32, SReflectionAttrType::Enum, 0};
		d.getRef = std::move(getRef);
		d.setRef = std::move(setRef);
		d.valueType = &typeid(EnumType);
		d.containerOps = std::make_unique<SPropertyContainerOps>();
		d.containerOps->enumNames = names;
		d.containerOps->enumValues.clear();
		d.containerOps->enumValues.reserve(names.size());
		// ★ 默认按 0,1,2... 连续赋值 —— 枚举值不连续时要在注册时自己覆盖 enumValues。
		for (size_t i = 0; i < names.size(); ++i)
			d.containerOps->enumValues.push_back(static_cast<int>(i));
		d.containerOps->getEnumValue = [](void* s) -> int {
			return static_cast<int>(*static_cast<const EnumType*>(s)); };
		d.containerOps->setEnumValue = [](void* s, int v) {
			*static_cast<EnumType*>(s) = static_cast<EnumType>(v); };
		return d;
	}

	// ★ 数组形态属性 —— 容器固定 std::vector<ElemType>
	template <typename ClassName, typename ElemType>
	SPropertyDesc MakeVectorProp(const char* name, SReflectionType elemRefType,
		std::function<void*(void*)> getRef) {
		using Vec = std::vector<ElemType>;
		SPropertyDesc d{name, elemRefType, SReflectionAttrType::Vector, 0};
		d.getRef = std::move(getRef);
		d.valueType = &typeid(Vec);
		d.containerOps = std::make_unique<SPropertyContainerOps>();
		SPropertyContainerOps* ops = d.containerOps.get();
		ops->elemType = &typeid(ElemType);
		// ★ 下面所有 lambda 的 self 都是【成员地址】(= getRef 的返回值),
		//   不是 obj —— 保持和 getRef 同一套约定。
		ops->getCount = [](void* s) -> size_t {
			return static_cast<Vec*>(s)->size(); };
		ops->getElemAt = [](void* s, size_t i) -> void* {
			return &(*static_cast<Vec*>(s))[i]; };
		ops->setElemAt = [](void* s, size_t i, const void* v) {
			(*static_cast<Vec*>(s))[i] = *static_cast<const ElemType*>(v); };
		ops->addElem = [](void* s) {
			static_cast<Vec*>(s)->emplace_back(); };
		ops->removeElem = [](void* s, size_t i) {
			Vec* v = static_cast<Vec*>(s);
			v->erase(v->begin() + static_cast<std::ptrdiff_t>(i)); };
		return d;
	}

	// ★ 键值形态属性 —— 容器固定 std::map<std::string, ValType>
	template <typename ClassName, typename ValType>
	SPropertyDesc MakeDictProp(const char* name, SReflectionType valRefType,
		std::function<void*(void*)> getRef) {
		using Map = std::map<std::string, ValType>;
		SPropertyDesc d{name, valRefType, SReflectionAttrType::Dict, 0};
		d.getRef = std::move(getRef);
		d.valueType = &typeid(Map);
		d.containerOps = std::make_unique<SPropertyContainerOps>();
		SPropertyContainerOps* ops = d.containerOps.get();
		ops->getKeyCount = [](void* s) -> size_t {
			return static_cast<Map*>(s)->size(); };
		ops->getKeyAt = [](void* s, size_t i) -> void* {
			Map* m = static_cast<Map*>(s);
			auto it = m->begin();
			std::advance(it, static_cast<std::ptrdiff_t>(i));
			return const_cast<std::string*>(&it->first); };
		ops->getValAt = [](void* s, size_t i) -> void* {
			Map* m = static_cast<Map*>(s);
			auto it = m->begin();
			std::advance(it, static_cast<std::ptrdiff_t>(i));
			return &it->second; };
		ops->setValAt = [](void* s, const char* k, const void* v) {
			(*static_cast<Map*>(s))[std::string(k)] = *static_cast<const ValType*>(v); };
		ops->addKey = [](void* s, const char* k) {
			(*static_cast<Map*>(s))[std::string(k)] = ValType(); };
		ops->removeKey = [](void* s, const char* k) {
			static_cast<Map*>(s)->erase(std::string(k)); };
		return d;
	}

	// ---------- 函数形态 ----------
	// ★ 这里【不做成员函数指针的模板推导】(参数列表要靠 index_sequence 展开,
	//   而 MSVC 对"主模板两个类型参数 + 偏特化里两个 pack"的匹配有坑: C3855
	//   "模板参数 A 与声明 Tuple 不兼容" + C3545)。
	//   改成【宏里显式给出参数类型】+ 宏直接生成 invoke lambda ——
	//   没有模板魔法, 一定能编过; 代价是参数个数最多支持 3 个。
	//   invoke 的 args 是"每个参数值的地址"数组, 由 Inspector 侧准备。
	inline SPropertyDesc MakeFuncProp(const char* name,
		std::function<void(void*, void**)> invoke,
		std::vector<SFuncArgDesc> args) {
		SPropertyDesc d{name, SReflectionType::Unknown, SReflectionAttrType::Func, 0};
		d.containerOps = std::make_unique<SPropertyContainerOps>();
		d.containerOps->invoke = std::move(invoke);
		d.containerOps->funcArgs = std::move(args);
		return d;
	}
}

// ★ SIX_REGISTER_CLASS: 只登记类型, 不生成"新建实例"工厂。
//   有些类没有默认构造(SRenderRes 只有 (shared_ptr<SMesh>, shared_ptr<SMaterial>)),
//   new ClassName() 编不过; 这类类型本来也不该出现在 "Add Component" 列表里
//   (没有 mesh 的渲染资源是废数据)。
#define SIX_REGISTER_CLASS(ClassName) \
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

// ★ SIX_REGISTER_CLASS_CREATABLE: 额外生成"新建实例"工厂(要求类有默认构造)
#define SIX_REGISTER_CLASS_CREATABLE(ClassName) \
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
#define SIX_REGISTER_PROPERTY(ClassName, PropertyName, RefType) \
    { \
        /* ★ 造探针期间置标志: 让 SEventTarget 构造时跳过注册(见 g_buildingReflectionProbe) */ \
        Six::g_buildingReflectionProbe = true; \
        static const ClassName _probe{}; \
        Six::g_buildingReflectionProbe = false; \
        Six::SPropertyDesc d{#PropertyName, RefType, Six::SReflectionAttrType::Value, \
            (size_t)((const char*)&_probe.PropertyName - (const char*)&_probe)}; \
        d.valueType = &typeid(decltype(_probe.PropertyName)); \
        /* ★ 同样自动生成 getAsset —— 内联成员万一也是资产承载方式, 也能显示路径。 */ \
        if constexpr (Six::SAssetCarrier<decltype(_probe.PropertyName)>::supported) \
            d.getAsset = &Six::SAssetCarrier<decltype(_probe.PropertyName)>::Extract; \
        /* ★ 同时生成 getRef —— Inspector 优先用它拿【成员的绝对地址】。 \
             原因: offset 是相对【派生类对象起点】算的, 而 Inspector 手里只有 \
             【基类指针】。SSystem/SProgram 都继承 SEventTarget(多继承), \
             基类子对象不在偏移 0 -> (char*)basePtr + offset 会读错位置。 \
             (曾经把 SEnvironment 的 m_sky 读成 0/64/255 就是这个坑) \
             私有成员在类内展开的 lambda 里可访问, 而这些宏都在类内调用。 */ \
        d.getRef = [](void* self) -> void* { \
            return static_cast<void*>(&static_cast<ClassName*>(self)->PropertyName); }; \
        Six::SGetRR().AddProperty(#ClassName, std::move(d)); \
    }
#define SIX_REGISTER_PROPERTY_AS(ClassName, PropertyName, RefType, Alias) \
    { \
        /* ★ 造探针期间置标志: 让 SEventTarget 构造时跳过注册(见 g_buildingReflectionProbe) */ \
        Six::g_buildingReflectionProbe = true; \
        static const ClassName _probe{}; \
        Six::g_buildingReflectionProbe = false; \
        Six::SPropertyDesc d{#Alias, RefType, Six::SReflectionAttrType::Value, \
            (size_t)((const char*)&_probe.PropertyName - (const char*)&_probe)}; \
        d.valueType = &typeid(decltype(_probe.PropertyName)); \
        /* ★ 同样自动生成 getAsset —— 内联成员万一也是资产承载方式, 也能显示路径。 */ \
        if constexpr (Six::SAssetCarrier<decltype(_probe.PropertyName)>::supported) \
            d.getAsset = &Six::SAssetCarrier<decltype(_probe.PropertyName)>::Extract; \
        /* ★ 同时生成 getRef —— Inspector 优先用它拿【成员的绝对地址】。 \
             原因: offset 是相对【派生类对象起点】算的, 而 Inspector 手里只有 \
             【基类指针】。SSystem/SProgram 都继承 SEventTarget(多继承), \
             基类子对象不在偏移 0 -> (char*)basePtr + offset 会读错位置。 \
             (曾经把 SEnvironment 的 m_sky 读成 0/64/255 就是这个坑) \
             私有成员在类内展开的 lambda 里可访问, 而这些宏都在类内调用。 */ \
        d.getRef = [](void* self) -> void* { \
            return static_cast<void*>(&static_cast<ClassName*>(self)->PropertyName); }; \
        Six::SGetRR().AddProperty(#ClassName, std::move(d)); \
    }

// ★ 引用通道(Asset 等非内联值)的属性注册 —— 必须在【类内】展开。
//   类内的 lambda 才有 private 访问权(命名空间作用域的 lambda 访问不到 private)。
//   getRef(obj) 返回指向成员本身的指针; setRef(obj, &新值) 写回。
//   ★ 展开成【单条语句】—— 调用处不加分号也能用(保持原有写法)。
#define SIX_REGISTER_PROPERTY_REF(ClassName, PropertyName, RefType) \
    Six::SGetRR().AddProperty(#ClassName, Six::MakeRefProp<ClassName, \
        decltype(static_cast<ClassName*>(nullptr)->PropertyName)>( \
        #PropertyName, RefType, \
        [](void* self) -> void* { \
            return static_cast<void*>(&static_cast<ClassName*>(self)->PropertyName); }, \
        [](void* self, const void* v) { \
            static_cast<ClassName*>(self)->PropertyName = \
                *static_cast<const decltype(static_cast<ClassName*>(nullptr)->PropertyName)*>(v); }, \
        &typeid(decltype(static_cast<ClassName*>(nullptr)->PropertyName))))
#define SIX_REGISTER_PROPERTY_REF_AS(ClassName, PropertyName, RefType, Alias) \
    Six::SGetRR().AddProperty(#ClassName, Six::MakeRefProp<ClassName, \
        decltype(static_cast<ClassName*>(nullptr)->PropertyName)>( \
        #Alias, RefType, \
        [](void* self) -> void* { \
            return static_cast<void*>(&static_cast<ClassName*>(self)->PropertyName); }, \
        [](void* self, const void* v) { \
            static_cast<ClassName*>(self)->PropertyName = \
                *static_cast<const decltype(static_cast<ClassName*>(nullptr)->PropertyName)*>(v); }, \
        &typeid(decltype(static_cast<ClassName*>(nullptr)->PropertyName))))

// ★ 枚举形态的属性注册 —— 必须在【类内】展开。
//   Names 用 '|' 分隔的显示名列表(直接写 {"A","B"} 会被预处理器按逗号拆开)。
//   枚举值默认按 0,1,2... 连续; 不连续时要在注册后自己改 containerOps->enumValues。
#define SIX_REGISTER_ENUM_PROPERTY(ClassName, PropertyName, EnumType, Names) \
    Six::SGetRR().AddProperty(#ClassName, Six::MakeEnumProp<ClassName, EnumType>( \
        #PropertyName, Six::SplitEnumNames(Names), \
        [](void* self) -> void* { \
            return static_cast<void*>(&static_cast<ClassName*>(self)->PropertyName); }, \
        [](void* self, const void* v) { \
            static_cast<ClassName*>(self)->PropertyName = \
                *static_cast<const EnumType*>(v); }))

#define SIX_REGISTER_VECTOR_PROPERTY(ClassName, PropertyName, ElemType, ElemRefType) \
    Six::SGetRR().AddProperty(#ClassName, Six::MakeVectorProp<ClassName, ElemType>( \
        #PropertyName, ElemRefType, \
        [](void* self) -> void* { \
            return static_cast<void*>(&static_cast<ClassName*>(self)->PropertyName); }))

#define SIX_REGISTER_DICT_PROPERTY(ClassName, PropertyName, ValType, ValRefType) \
    Six::SGetRR().AddProperty(#ClassName, Six::MakeDictProp<ClassName, ValType>( \
        #PropertyName, ValRefType, \
        [](void* self) -> void* { \
            return static_cast<void*>(&static_cast<ClassName*>(self)->PropertyName); }))

#define SIX_REGISTER_FUNC_PROPERTY(ClassName, MethodName) \
    Six::SGetRR().AddProperty(#ClassName, Six::MakeFuncProp(#MethodName, \
        [](void* self, void** args) { \
            static_cast<ClassName*>(self)->MethodName(); }, \
        {}))

#define SIX_REGISTER_FUNC_PROPERTY1(ClassName, MethodName, T1) \
    Six::SGetRR().AddProperty(#ClassName, Six::MakeFuncProp(#MethodName, \
        [](void* self, void** args) { \
            static_cast<ClassName*>(self)->MethodName( \
                *static_cast<T1*>(args[0])); }, \
        { Six::SFuncArgDesc{ #T1, Six::SReflectionTypeOf<T1>::value } }))

#define SIX_REGISTER_FUNC_PROPERTY2(ClassName, MethodName, T1, T2) \
    Six::SGetRR().AddProperty(#ClassName, Six::MakeFuncProp(#MethodName, \
        [](void* self, void** args) { \
            static_cast<ClassName*>(self)->MethodName( \
                *static_cast<T1*>(args[0]), \
                *static_cast<T2*>(args[1])); }, \
        { Six::SFuncArgDesc{ #T1, Six::SReflectionTypeOf<T1>::value }, \
          Six::SFuncArgDesc{ #T2, Six::SReflectionTypeOf<T2>::value } }))

#define SIX_REGISTER_FUNC_PROPERTY3(ClassName, MethodName, T1, T2, T3) \
    Six::SGetRR().AddProperty(#ClassName, Six::MakeFuncProp(#MethodName, \
        [](void* self, void** args) { \
            static_cast<ClassName*>(self)->MethodName( \
                *static_cast<T1*>(args[0]), \
                *static_cast<T2*>(args[1]), \
                *static_cast<T3*>(args[2])); }, \
        { Six::SFuncArgDesc{ #T1, Six::SReflectionTypeOf<T1>::value }, \
          Six::SFuncArgDesc{ #T2, Six::SReflectionTypeOf<T2>::value }, \
          Six::SFuncArgDesc{ #T3, Six::SReflectionTypeOf<T3>::value } }))
