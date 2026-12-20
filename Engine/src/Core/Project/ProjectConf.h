#pragma once
#include "../Assets/Json.h"
#include "../Assets/AssetsManager.h"
#include <map>

namespace Six {
	// ★ 配置项的值类型 —— 决定 UI 用什么控件编辑
	//   Int    -> ImGui::InputInt
	//   Bool   -> ImGui::Checkbox
	//   Float  -> ImGui::InputFloat
	//   String -> ImGui::InputText
	//   Array  -> JSON 文本编辑(ImGui 没有数组控件)
	//   Color  -> 颜色选择器。json 里用【对象】形式存:
	//              { "r": 1.0, "g": 1.0, "b": 1.0, "a": 1.0 }
	//            ★ 用对象而不是数组, 是为了跟 Array 区分开:
	//              数组形状既可能是普通数组也可能是颜色, 判型就变成"猜"了。
	enum class SConfValueType {
		Int, Bool, Float, String, Array, Color, Unknown
	};

	// ★ 一个配置资产(就是 *.sixassets.json 里 "asset-type": "Config" 的那种文件)
	class SIXAPI SProjConfig : public SAsset {
	public:
		// ★ 建空壳工厂: 给 SAssetsManager 用的 creator。
		//   只 new 出来, 不读盘 —— 数据由下面的 Load(path) 填。
		static std::shared_ptr<SProjConfig> Create();

		// ★ 资产自己读盘: 读一个 *.sixassets.json。
		//   成功返回 this, 失败返回 nullptr。
		//   (可以重复调用 = 重新读盘刷新内容)
		SAsset* Load(SPath& path) override;

		// ★ 类型化取值: 只在【本配置集】自己的 "items" 里找,
		//   不会串到别的配置集(全局平铺查找在 SProjSetting::GetConfigInt 里)。
		//   类型对不上 / 没有这个 key -> 返回 fallback。
		std::string GetStr(const std::string& key, const std::string& fallback = "") const;
		int         GetInt(const std::string& key, int fallback = 0) const;
		bool        GetBool(const std::string& key, bool fallback = false) const;
		float       GetFloat(const std::string& key, float fallback = 0.0f) const;
		// 数组类型(如 "window-clear-color": [r,g,b,a])
		//   元素类型对不上(比如数组里混了字符串) -> 整体返回 fallback
		//   ★ 数字数组 int/float 都能用 GetFloatArray 取(元素是 number 就收)
		std::vector<float>       GetFloatArray(const std::string& key, const std::vector<float>& fallback = {}) const;
		std::vector<std::string> GetStrArray  (const std::string& key, const std::vector<std::string>& fallback = {}) const;
		std::vector<bool>        GetBoolArray (const std::string& key, const std::vector<bool>& fallback = {}) const;

		// 本配置集里有没有这个 key
		bool Has(const std::string& key) const;
		// ★ 本配置集里所有 key (字典序)
		std::vector<std::string> GetKeys() const;

		const Json& GetJson() const { return m_js; }

		// ★ 自己来自哪个文件(Save 时要按来源文件分组写回)
		const SPath& GetPath() const { return m_path; }

		// ★ 资产名("asset-name")
		//   只是元信息/分组名: UI 上用来分组显示,
		//   引擎查配置项时【不】用它 —— 直接在所有配置集的 items 里找。
		const std::string& GetAssetName() const { return m_assetName; }

		// ---- ★ 可编辑(P 版本) ----
		// 值类型(决定 UI 用什么控件); 没有这个 key 返回 Unknown
		SConfValueType GetValueType(const std::string& key) const;
		// ★ 可写取值: 第一次访问时从 json 取值填进物化缓存, 之后指针稳定
		//   (ImGui 的 InputXXX 要绑定一个稳定的地址)
		//   类型对不上返回 nullptr —— 调用方必须判空
		std::string* GetStrP  (const std::string& key, const std::string& fallback = "");
		int*         GetIntP  (const std::string& key, int fallback = 0);
		bool*        GetBoolP (const std::string& key, bool fallback = false);
		float*       GetFloatP(const std::string& key, float fallback = 0.0f);
		// 数组: 以 JSON 文本形式编辑(ApplySlots 时解析, 解析失败会报错不写)
		std::string* GetArrayJsonP(const std::string& key);
		// 颜色: 返回 4 个 float(r,g,b,a)的地址 —— 直接绑给 ImGui::ColorEdit4
		//   (指针稳定: 物化缓存是 std::map, 节点地址不会变)
		float* GetColorP(const std::string& key);
		// 物化缓存里有没有被改过的值(决定要不要写回磁盘)
		bool HasPendingChanges() const;
		// 把物化缓存写回内存里的 json。false = 某个数组解析失败(整体不写)
		bool ApplySlots(std::string* errMsg = nullptr);
	private:
		// ★ 一个可编辑的配置项
		struct Slot {
			SConfValueType type = SConfValueType::Unknown;
			std::string str;      // String / Array(存 JSON 文本)
			int         i = 0;
			bool        b = false;
			float       f = 0.0f;
			float       color[4] = { 0.f, 0.f, 0.f, 1.f };   // Color: r,g,b,a
			// 原值快照: 用来判断"到底改没改"(访问过 != 改过)
			std::string origStr;
			int         origI = 0;
			bool        origB = false;
			float       origF = 0.0f;
			float       origColor[4] = { 0.f, 0.f, 0.f, 1.f };
		};
		Slot& EnsureSlot(const std::string& key);
		static bool IsSlotDirty(const Slot& s);
		// ★ key -> slot。std::map 的节点地址稳定 -> 取出来的指针一直有效
		std::map<std::string, Slot> m_slots;
		// ★ 必须是值,不能用指针:
		//   SLoadJS 按值返回 Json(临时对象),对它取地址得到的是函数返回后就失效的悬垂指针
		Json m_js;
		SPath m_path;
		std::string m_assetName;
	};
}
