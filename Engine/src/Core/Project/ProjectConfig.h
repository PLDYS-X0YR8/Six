#pragma once
#include "spch.h"

namespace Six {
	// ★ 前向声明即可: 本头刻意【不】include Json.h / ProjectConf.h
	//   (那两个会拖进 953KB 的 json.hpp, 每个 TU 多编 2~4 秒)
	class SProjConfig;

	// ★ 全局便捷入口(纯薄转发, 真正的实现在 SProject / SProjSetting 里)
	//
	//   不想每次都写 Six::SGetProject()->GetConfigInt(...) 的时候用这些。
	//   要更细的控制(拿 SProjSetting* / 配置对象 / 原始 json)就直接:
	//     #include "Core/Project/Project.h"       -> SGetProject()->GetSetting()->...
	//     #include "Core/Project/ProjectConf.h"   -> 配置对象 SProjConfig
	//
	// ★ 这个头不拉 json.hpp ✅
	//   真正的项目对象入口是 Six::SGetProject()(在 AppContext.h),
	//   它**永不返回 null**: 找不到项目文件时给一个空项目,
	//   用 IsLoaded() 区分"没配置"和"配置是空的"。
	SIXAPI bool SHasProjectConfig();

	// ---- 平铺查找: 在【所有】配置集里找 key, 第一个命中即返回 ----
	//   ⚠️ 多个配置集有同名 key 时, 命中哪个取决于配置文件名字典序。
	//     需要确定性 -> 用下面的 In 版(指定配置集) 或 SGetConfig(拿对象)。
	SIXAPI std::string SGetConfigStr (const std::string& key, const std::string& fallback = "");
	SIXAPI int         SGetConfigInt (const std::string& key, int fallback = 0);
	SIXAPI bool        SGetConfigBool(const std::string& key, bool fallback = false);
	SIXAPI float        SGetConfigFloat(const std::string& key, float fallback = 0.f);

	// ---- ★ 指定配置集查找: 只在 asset-name == configName 的那个配置集里找 ----
	//   (后缀 In = "in this config set"; 故意不跟上面重载 ——
	//    SGetConfigStr("a","b") 到底该解读成 key+fallback 还是 config+key 会产生歧义)
	SIXAPI std::string SGetConfigStrIn (const std::string& configName, const std::string& key, const std::string& fallback = "");
	SIXAPI int         SGetConfigIntIn (const std::string& configName, const std::string& key, int fallback = 0);
	SIXAPI bool        SGetConfigBoolIn(const std::string& configName, const std::string& key, bool fallback = false);
	SIXAPI float        SGetConfigFloatIn(const std::string& configName, const std::string& key, float fallback = 0.f);
	// 数组: 元素类型不符 / key 不存在 / 配置集不存在 -> 返回 fallback
	SIXAPI std::vector<float>       SGetConfigFloatArrayIn(const std::string& configName, const std::string& key, const std::vector<float>& fallback = {});
	SIXAPI std::vector<std::string> SGetConfigStrArrayIn  (const std::string& configName, const std::string& key, const std::vector<std::string>& fallback = {});
	SIXAPI std::vector<bool>        SGetConfigBoolArrayIn (const std::string& configName, const std::string& key, const std::vector<bool>& fallback = {});

	// ---- ★ 拿配置对象 / 拿列表 ----
	//   拿对象(要调 GetStr/GetInt 等成员方法的话, 自己 include ProjectConf.h)
	SIXAPI const SProjConfig* SGetConfig(const std::string& configName);
	// 所有配置集的 "asset-name" 列表
	SIXAPI std::vector<std::string> SGetConfigNames();
	// 跨所有配置集的所有 key (去重 + 字典序)
	SIXAPI std::vector<std::string> SGetConfigKeys();

	// 把内存里的改动写回磁盘(proj 文件 + 被访问过的 conf 键)
	SIXAPI bool SSaveProjectConfig();
}
