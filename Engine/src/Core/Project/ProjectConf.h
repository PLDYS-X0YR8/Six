#pragma once
#include "../Assets/Json.h"
#include "../Assets/AssetsManager.h"

namespace Six {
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
	private:
		// ★ 必须是值,不能用指针:
		//   SLoadJS 按值返回 Json(临时对象),对它取地址得到的是函数返回后就失效的悬垂指针
		Json m_js;
		SPath m_path;
		std::string m_assetName;
	};
}
