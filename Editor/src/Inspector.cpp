#include "Inspector.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <typeinfo>
#include <unordered_map>
#include "Utils.h"

namespace SixEditor {

	// ★ 三类用固定色区分: Components=蓝 / Programs=红 / Systems=绿
	static const ImVec4 kColorComponent(0.16f, 0.38f, 0.68f, 1.00f);
	static const ImVec4 kColorProgram(0.70f, 0.22f, 0.22f, 1.00f);
	static const ImVec4 kColorSystem(0.18f, 0.48f, 0.24f, 1.00f);

	// ★ 头部染色: CollapsingHeader / TreeNode(Framed) 的框走的是 ImGuiCol_Header,
	//   所以 Push 这三个颜色就是染"头部块", 文字不受影响。
	static void PushHeaderColor(const ImVec4& c) {
		ImGui::PushStyleColor(ImGuiCol_Header, c);
		ImGui::PushStyleColor(ImGuiCol_HeaderHovered, c);
		ImGui::PushStyleColor(ImGuiCol_HeaderActive, c);
	}
	static void PopHeaderColor() { ImGui::PopStyleColor(3); }

	// ★ 按【类型】画一个值控件 —— addr 指向该成员的实际内存。
	//   offset 通道传 (char*)obj + offset;
	//   引用通道传 getRef() 拿到的成员地址(本身就是成员地址)。
	//   两条通道共用这一个函数 —— 不然新增类型要改两处, 迟早漏。
	// ★ 返回"值有没有被改" —— Inspector 靠它给带脏标记的对象标脏。
	//   ★ 为什么必须这样: 控件是【直接写成员内存】的, 不会走 setter ——
	//     所以 SAudioSource::SetVolume() 里的 MarkDirty() 永远不会被触发,
	//     AudioSystem::CheckDirty() 就永远推不到新值(拖拽改了但没 dirty)。
	// ★ valueType: 成员的真实 C++ 类型 —— 用来分辨"同一个 SReflectionType 下的不同宽度"
	//   (Color 可以是 glm::vec3 也可以是 glm::vec4)。
	//   拿不到(nullptr)时按各类型的老默认行为走。
	static bool DrawValueByType(Six::SReflectionType type, void* addr,
	                            const std::string& lbl, const std::string& name,
	                            const std::type_info* valueType = nullptr) {
		bool changed = false;
		switch (type) {
		case Six::SReflectionType::Bool: {
			bool* v = (bool*)addr;
			changed = ImGui::Checkbox(lbl.c_str(), v);
			break; }
		// ★ Double / UDouble 必须用 double* —— 以前跟 Float 共用一个分支,
		//   拿 float* 去写 8 字节的 double, 只会写坏其中 4 字节。
		case Six::SReflectionType::Double: {
			double* v = (double*)addr;
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			changed = ImGui::DragScalar(lbl.c_str(), ImGuiDataType_Double, v, 0.1f);
			break; }
		case Six::SReflectionType::Float: {
			float* v = (float*)addr;
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			changed = ImGui::DragFloat(lbl.c_str(), v, 0.1f);
			break; }
		case Six::SReflectionType::UDouble: {
			double* v = (double*)addr;
			const double mn = 0.0, mx = (double)FLT_MAX;
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			changed = ImGui::DragScalar(lbl.c_str(), ImGuiDataType_Double, v, 0.1f, &mn, &mx);
			break; }
		case Six::SReflectionType::UFloat: {
			float* v = (float*)addr;
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			changed = ImGui::DragFloat(lbl.c_str(), v, 0.1f,0.f,FLT_MAX);
			break; }
		case Six::SReflectionType::Int32: {
			int* v = (int*)addr;
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			changed = ImGui::DragInt(lbl.c_str(), v, 1);
			break; }
		case Six::SReflectionType::UInt32: {
			unsigned int* v = (unsigned int*)addr;
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			changed = ImGui::DragScalar(lbl.c_str(), ImGuiDataType_U32, v, 1.0f);
			break; }
		case Six::SReflectionType::Vec2: {
			glm::vec2* v = (glm::vec2*)addr;
			float tmp[2] = { v->x, v->y };
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			if (ImGui::DragFloat2(lbl.c_str(), tmp, 0.1f))
			{
				*v = glm::vec2(tmp[0], tmp[1]);
				changed = true;
			}
			break; }
		case Six::SReflectionType::Vec3: {
			glm::vec3* v = (glm::vec3*)addr;
			float tmp[3] = { v->x, v->y, v->z };
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			if (ImGui::DragFloat3(lbl.c_str(), tmp, 0.1f))
			{
				*v = glm::vec3(tmp[0], tmp[1], tmp[2]);
				changed = true;
			}
			break; }
		case Six::SReflectionType::Vec4: {
			glm::vec4* v = (glm::vec4*)addr;
			float tmp[4] = { v->x, v->y, v->z,v->w };
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			if (ImGui::DragFloat4(lbl.c_str(), tmp, 0.1f))
			{
				*v = glm::vec4(tmp[0], tmp[1], tmp[2],tmp[3]);
				changed = true;
			}
			break; }
		case Six::SReflectionType::Mat4: {
			glm::mat4* v = (glm::mat4*)addr;

			// 1. 从当前矩阵提取 TRS (每帧提取，保证与底下的网格同步)
			glm::vec3 translation = glm::vec3((*v)[3]); // 第 4 列
			glm::vec3 scale = glm::vec3(
				glm::length(glm::vec3((*v)[0])),
				glm::length(glm::vec3((*v)[1])),
				glm::length(glm::vec3((*v)[2]))
			);

			// 提取旋转矩阵（排除缩放）
			glm::mat3 rotMat = glm::mat3(
				glm::vec3((*v)[0]) / (scale.x != 0.0f ? scale.x : 1.0f),
				glm::vec3((*v)[1]) / (scale.y != 0.0f ? scale.y : 1.0f),
				glm::vec3((*v)[2]) / (scale.z != 0.0f ? scale.z : 1.0f)
			);
			glm::vec3 eulerRad = glm::eulerAngles(glm::quat_cast(rotMat));
			glm::vec3 eulerDeg = glm::degrees(eulerRad);

			bool trsChanged = false;
			if (ImGui::TreeNode("Transform (TRS)")) {
				ImGui::PushID("TRS"); // 防止和底下的网格 ID 冲突

				if (ImGui::DragFloat3("Translation", &translation.x, 0.1f)) trsChanged = true;

				if (ImGui::DragFloat3("Rotation", &eulerDeg.x, 0.5f)) {
					eulerRad = glm::radians(eulerDeg);
					trsChanged = true;
				}

				if (ImGui::DragFloat3("Scale", &scale.x, 0.01f)) trsChanged = true;

				ImGui::PopID();
				ImGui::TreePop();
			}
			if (trsChanged) {
				glm::mat4 T = glm::translate(glm::mat4(1.0f), translation);
				glm::mat4 R = glm::mat4_cast(glm::quat(eulerRad));
				glm::mat4 S = glm::scale(glm::mat4(1.0f), scale);
				*v = T * R * S;
				changed = true;
			}
			for (int row = 0; row < 4; ++row) {
				ImGui::PushID(row);
				float cellWidth = ImGui::GetContentRegionAvail().x / 4.0f - 4.0f;

				for (int col = 0; col < 4; ++col) {
					ImGui::PushID(col);
					ImGui::SetNextItemWidth(cellWidth);
					changed |= ImGui::DragFloat("##cell", &(*v)[col][row], 0.1f);

					if (col < 3) ImGui::SameLine();
					ImGui::PopID();
				}
				ImGui::PopID();
			}
			break;
		}
		case Six::SReflectionType::Color: {
			// ★ 按成员的真实类型分派: vec3 -> ColorEdit3, vec4 -> ColorEdit4。
			//   以前是无条件硬转成 glm::vec3* —— 一旦有人拿 SReflectionType::Color
			//   注册一个 vec2 之类的成员, ColorEdit3 会往 8 字节的成员里写 12 字节,
			//   直接把后面的内存写坏。认不出的类型干脆别画。
			if (valueType && *valueType == typeid(glm::vec4)) {
				glm::vec4* v = (glm::vec4*)addr;
				float tmp[4] = { v->x, v->y, v->z, v->w };
				ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
				if (ImGui::ColorEdit4(lbl.c_str(), tmp, ImGuiColorEditFlags_AlphaBar)) {
					*v = glm::vec4(tmp[0], tmp[1], tmp[2], tmp[3]);
					changed = true;
				}
			}
			else if (!valueType || *valueType == typeid(glm::vec3)) {
				glm::vec3* v = (glm::vec3*)addr;
				float tmp[3] = { v->x, v->y, v->z };
				ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
				if (ImGui::ColorEdit3(lbl.c_str(), tmp, 0)) {
					*v = glm::vec3(tmp[0], tmp[1], tmp[2]);
					changed = true;
				}
			}
			else {
				ImGui::TextDisabled("%s (unsupported color type)", name.c_str());
			}
			break; }
		case Six::SReflectionType::Quat: {
			glm::quat* v = (glm::quat*)addr;
			// ★ 欧拉角(度)显示+编辑 —— Unity/Unreal 的做法。
			//   GLM 的 eulerAngles(q) 返回 (X角, Y角, Z角),
			//   和 quat(vec3) 的构造顺序一致 -> 显示->编辑能原样往返。
			const glm::vec3 e = glm::degrees(glm::eulerAngles(*v));
			float tmp[3] = { e.x, e.y, e.z };
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			if (ImGui::DragFloat3(lbl.c_str(), tmp, 0.5f)) {
				// ★ GLM 1.0.3 没有 quat(x,y,z) 三参构造, 从欧拉角只能用 quat(vec3)
				//   (顺序 pitch=X, yaw=Y, roll=Z, 和 eulerAngles() 的返回顺序一致)
				*v = glm::normalize(glm::quat(glm::vec3(
					glm::radians(tmp[0]), glm::radians(tmp[1]), glm::radians(tmp[2]))));
				changed = true;
			}
			break; }
		case Six::SReflectionType::String:{
			std::string* s = (std::string*)addr;
			changed = ImGui::InputText(lbl.c_str(), s);
			break;
		}
		// ★ Char / UChar 走临时缓冲: ImGui::InputText 至少要 2 字节(带结尾'\0'),
		//   直接拿 1 字节的成员当缓冲 -> 永远只能显示空串, 改不了。
		case Six::SReflectionType::Char: {
			char* s = (char*)addr;
			char tmp[2] = { *s, '\0' };
			if (ImGui::InputText(lbl.c_str(), tmp, 2)) { *s = tmp[0]; changed = true; }
			break;
		}
		case Six::SReflectionType::UChar: {
			unsigned char* s = (unsigned char*)addr;
			char tmp[2] = { (char)*s, '\0' };
			if (ImGui::InputText(lbl.c_str(), tmp, 2)) { *s = (unsigned char)tmp[0]; changed = true; }
			break;
		}
		default:
			ImGui::TextDisabled("%s (unsupported)", name.c_str());
			break;
		}
		return changed;
	}

	// ============================================================
	//  容器形态: Enum / Vector / Dict / Func
	// ============================================================

	// ★ 枚举形态 —— Combo。
	//   当前值 -> 在 enumValues 里找下标 -> 画 Combo; 选中后写回。
	static bool DrawEnumProp(const Six::SPropertyDesc& p, void* obj, const std::string& lbl) {
		auto* ops = p.containerOps.get();
		if (!ops || !ops->getEnumValue) return false;
		void* member = p.getRef ? p.getRef(obj) : nullptr;
		if (!member) return false;

		const int cur = ops->getEnumValue(member);
		int curIdx = -1;
		for (size_t i = 0; i < ops->enumValues.size(); ++i) {
			if (ops->enumValues[i] == cur) { curIdx = static_cast<int>(i); break; }
		}
		const std::string preview = (curIdx >= 0 && curIdx < static_cast<int>(ops->enumNames.size()))
			? ops->enumNames[curIdx] : "<?>";

		bool changed = false;
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
		if (ImGui::BeginCombo(lbl.c_str(), preview.c_str())) {
			for (size_t i = 0; i < ops->enumNames.size(); ++i) {
				const bool sel = (static_cast<int>(i) == curIdx);
				if (ImGui::Selectable(ops->enumNames[i].c_str(), sel)) {
					ops->setEnumValue(member, ops->enumValues[i]);
					changed = true;
				}
			}
			ImGui::EndCombo();
		}
		return changed;
	}

	// ★ 数组形态 —— 子表: 序号 | 元素 | [x]。
	//   ⚠ 元素地址每帧都要重取: std::vector 扩容会让旧地址失效。
	static bool DrawVectorProp(const Six::SPropertyDesc& p, void* obj) {
		auto* ops = p.containerOps.get();
		if (!ops || !ops->getCount || !ops->getElemAt) return false;
		void* member = p.getRef ? p.getRef(obj) : nullptr;
		if (!member) return false;

		bool changed = false;

		const size_t n = ops->getCount(member);
		ImGui::BeginTable(("##vec." + p.name).c_str(), 3,
			ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_SizingStretchProp |
			ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersOuter);
		ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 24.f);
		// ★ Value 必须用 WidthStretch —— 它要吃掉所有剩余宽度。
		//   只写 SizingFixedFit 的话, 列宽按【内容】算, 而内容是 DragFloat,
		//   它的宽度又来自 GetContentRegionAvail() -> 反馈循环 -> 列被压扁。
		ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 24.f);
		for (size_t i = 0; i < n; ++i) {
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::AlignTextToFramePadding();
			ImGui::Text("%zu", i);
			ImGui::TableNextColumn();
			void* elem = ops->getElemAt(member, i);
			if (elem) {
				changed |= DrawValueByType(p.type, elem,
					"##" + p.name + "[" + std::to_string(i) + "]", p.name,
					ops->elemType);
			} else {
				ImGui::TextDisabled("(null)");
			}
			ImGui::TableNextColumn();
			if (ImGui::SmallButton(std::format("x##{}",i).c_str()) && ops->removeElem) {
				ops->removeElem(member, i);
				changed = true;
				break;   // ★ 删掉一个就停 —— 后面元素的序号会整体前移
			}
		}
		ImGui::EndTable();
		if (ops->addElem && ImGui::SmallButton("+")) {
			ops->addElem(member);
			changed = true;
		}
		return changed;
	}

	// ★ 键值形态 —— 子表: key | value | [x]。
	//   key 只读(改 key 等于删了旧的插新的, 收益低风险高)。
	static bool DrawDictProp(const Six::SPropertyDesc& p, void* obj) {
		auto* ops = p.containerOps.get();
		if (!ops || !ops->getKeyCount || !ops->getKeyAt || !ops->getValAt) return false;
		void* member = p.getRef ? p.getRef(obj) : nullptr;
		if (!member) return false;

		bool changed = false;

		const size_t n = ops->getKeyCount(member);
		ImGui::BeginTable(("##dict." + p.name).c_str(), 3,
			ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_SizingStretchProp |
			ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersOuter);
		ImGui::TableSetupColumn("Key", ImGuiTableColumnFlags_WidthFixed, 72.f);
		// ★ 同上: Value 吃掉剩余宽度, 否则 key 列会把值挤成 "0.0("
		ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 24.f);
		for (size_t i = 0; i < n; ++i) {
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			const std::string* key = static_cast<const std::string*>(ops->getKeyAt(member, i));
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(key ? key->c_str() : "?");
			ImGui::TableNextColumn();
			void* val = ops->getValAt(member, i);
			if (val) {
				changed |= DrawValueByType(p.type, val,
					"##" + p.name + ".v" + std::to_string(i), p.name,
					ops->elemType);
			} else {
				ImGui::TextDisabled("(null)");
			}
			ImGui::TableNextColumn();
			if (ImGui::SmallButton(std::format("x##{}", i).c_str()) && ops->removeKey && key) {
				ops->removeKey(member, key->c_str());
				changed = true;
				break;
			}
		}
		ImGui::EndTable();

		// 新增: 一个 key 输入框 + [+] 按钮
		if (ops->addKey) {
			ImGui::PushID(("##dictkey." + p.name).c_str());
			static std::unordered_map<ImGuiID, std::vector<char>> keyStore;
			ImGuiID id = ImGui::GetID("key");
			auto& buf = keyStore[id];
			if (buf.size() < 64) buf.resize(64, 0);
			// ★ 宽度不能算成负数: SetNextItemWidth 传负值会触发 ImGui 断言。
			const float w = ImGui::GetContentRegionAvail().x;
			ImGui::SetNextItemWidth(w > 48.f ? w - 40.f : w);
			ImGui::InputText("##k", buf.data(), 64);
			ImGui::SameLine();
			if (ImGui::SmallButton("+") && buf[0] != '\0') {
				ops->addKey(member, buf.data());
				changed = true;
			}
			ImGui::PopID();
		}
		return changed;
	}

	// ★ 函数形态 —— 先画参数, 再一个 [Invoke] 按钮。
	//   参数值存在 static map 里(按 ImGuiID)—— ImGui 的控件需要地址稳定。
	static void DrawFuncProp(const Six::SPropertyDesc& p, void* obj) {
		auto* ops = p.containerOps.get();
		if (!ops || !ops->invoke) return;

		static std::unordered_map<ImGuiID, std::vector<char>> argStore;
		std::vector<void*> argPtrs;
		for (size_t i = 0; i < ops->funcArgs.size(); ++i) {
			const auto& a = ops->funcArgs[i];
			size_t sz = 4;
			switch (a.type) {
			case Six::SReflectionType::Bool:
			case Six::SReflectionType::Char:
			case Six::SReflectionType::UChar:  sz = 1; break;
			case Six::SReflectionType::Int16:
			case Six::SReflectionType::UInt16: sz = 2; break;
			case Six::SReflectionType::Int64:
			case Six::SReflectionType::UInt64:
			case Six::SReflectionType::Double:  sz = 8; break;
			case Six::SReflectionType::String:  sz = 64; break;
			default: sz = 4; break;
			}
			const std::string lbl = "##" + p.name + ".arg" + std::to_string(i);
			ImGuiID id = ImGui::GetID(lbl.c_str());
			auto& buf = argStore[id];
			if (buf.size() < sz) buf.resize(sz, 0);
			argPtrs.push_back(buf.data());

			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			switch (a.type) {
			case Six::SReflectionType::Bool: {
				bool* v = (bool*)buf.data();
				ImGui::Checkbox(lbl.c_str(), v);
				break; }
			case Six::SReflectionType::Float: {
				float* v = (float*)buf.data();
				ImGui::DragFloat(lbl.c_str(), v, 0.1f);
				break; }
			case Six::SReflectionType::Int32: {
				int* v = (int*)buf.data();
				ImGui::DragInt(lbl.c_str(), v, 1);
				break; }
			case Six::SReflectionType::String: {
				ImGui::InputText(lbl.c_str(), buf.data(), (int)sz);
				break; }
			default:
				ImGui::TextDisabled("%s (unsupported arg)", a.name.c_str());
				break;
			}
		}
		if (ImGui::Button(("Invoke " + p.name).c_str()))
			ops->invoke(obj, argPtrs.empty() ? nullptr : argPtrs.data());
	}

	// ★ 通用反射绘制 —— 一个属性的值控件。
	//   两条通道:
	//     offset 通道(内联值: Float/Bool/Vec3/Quat) -> 直接改内存
	//     引用通道(Ref: 私有成员/非内联值)           -> getRef 拿成员地址
	//   ★ label 由调用方给(必须全局唯一): 不同组件可能有同名字段,
	//     只用字段名做 ID 会撞车 —— 所以带上前缀 "类型名.字段名"。
	//   ★ dirtyable: 对象带脏标记时传进来(SDirtyBase 是可选混入的,
	//     探不到就是 nullptr)。值一改就给它标脏。
	// ★ 返回"值有没有被改" —— 调用方据此给【场景】标脏(见下面的 DrawSection 调用处)。
	static bool DrawProperty(const Six::SPropertyDesc& p, void* obj, const std::string& idPrefix,
	                         Six::SDirtyBase* dirtyable) {
		const std::string lbl = "##" + idPrefix;

		// ---------- 容器形态(Enum/Vector/Dict/Func) ----------
		switch (p.attrType) {
		case Six::SReflectionAttrType::Enum: {
			const bool c = DrawEnumProp(p, obj, lbl);
			if (c && dirtyable) dirtyable->MarkDirty();
			return c;
		}
		case Six::SReflectionAttrType::Vector: {
			const bool c = DrawVectorProp(p, obj);
			if (c && dirtyable) dirtyable->MarkDirty();
			return c;
		}
		case Six::SReflectionAttrType::Dict: {
			const bool c = DrawDictProp(p, obj);
			if (c && dirtyable) dirtyable->MarkDirty();
			return c;
		}
		case Six::SReflectionAttrType::Func:
			// ★ Func 是"调方法", 不是改值 —— 不标脏。
			DrawFuncProp(p, obj);
			return false;
		default:
			break;
		}

		// ---------- 引用通道(Ref) ----------
		//   ★ 判据只看 getRef —— 不看 attrType:
		//   SIX_REGISTER_PROPERTY_REF 的 offset 恒为 0, 一旦 attrType 标错就会掉到
		//   offset 通道去读 obj+0(对象头部) -> 读出随机值。
		if (p.getRef) {
			void* member = p.getRef(obj);
			if (!member) return false;
			// ★ 资产路径 —— 由反射层提供的 getAsset 回调自动提取。
			//   以前是在这里枚举具体类型(shared_ptr<SMesh>/<SMaterial>/<SModel>/
			//   <SSceneTree>/<SAudioRes>), 结果 SAssetsHandle 那种
			//   (SAudioSource::source 只存 uuid)漏了 -> 匹配不上就静默落到
			//   "(none)"。看着像"没有资产", 其实是"不认识这个类型"。
			//   现在识别逻辑下沉到 Reflection.h 的 SAssetCarrier, 这里只管调用。
			if (p.getAsset) {
				const Six::SAsset* asset = p.getAsset(member);
				if (!asset) {
					// 认得出承载方式, 但资产本身是空的
					ImGui::TextDisabled("(none)");
					return false;
				}
				// 路径很长, 单元格里会被裁掉 -> 单元格只显示文件名, 完整路径放 tooltip
				const std::string fullPath = asset->GetPath();
				const std::string path = Six::SPath(fullPath).ToPath().filename().string();
				if (path.empty()) {
					// ★ 运行时创建的 mesh/material 不走资产系统 -> 没有路径。
					//   直接显示空字符串的话, 用户会以为"这个字段没加载出来"。
					ImGui::TextDisabled("(runtime)");
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("created at runtime - no asset file");
				} else {
					ImGui::TextUnformatted(path.c_str());
					if (ImGui::IsItemHovered())
						ImGui::SetTooltip("%s", fullPath.c_str());
					ImGui::SameLine();
					Six::STexture* myIconTex = Six::STexture::Create(Six::SPath("#Icon/asset.png"));
					ImTextureID myIconID = (ImTextureID)(intptr_t)myIconTex->GetID();
					static int thisbuttonused = 0;
					thisbuttonused++;
					ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2.0f, 2.0f));
					if (ImGui::ImageButton(std::format("##asset{}", thisbuttonused).c_str(), myIconID, ImVec2(18.0f, 18.0f), ImVec2(0, 1), ImVec2(1, 0))) {
						SIXLOG(Six::SLogLevel::Info, "Clicked my custom icon!", "Editor");
					}
					ImGui::PopStyleVar();
				}
				return false;
			}
			// ★ 属性声明成 Asset, 但成员的承载方式还没被识别 ->
			//   明确说"不支持", 别伪装成 "(none)"(那是"认得出类型但没资产")。
			if (p.type == Six::SReflectionType::Asset) {
				ImGui::TextDisabled("(unsupported)");
				return false;
			}
			// ★ 普通值(Colors / Float / Vec3 ...)也走引用通道:
			//   SIX_REGISTER_PROPERTY_REF 不只用来装 shared_ptr ——
			//   SEnvironment 的 m_sky/m_ground/m_intensity 就是 glm::vec3 / float,
			//   它们不是 Asset, 原来一律落到 "(none)"。
			//   member 本身就是成员地址, 直接改它的内存 = 改成员本身。
			const bool c = DrawValueByType(p.type, member, lbl, p.name, p.valueType);
			if (c && dirtyable) dirtyable->MarkDirty();
			return c;
		}
		const bool c = DrawValueByType(p.type, (char*)obj + p.offset, lbl, p.name, p.valueType);
		if (c && dirtyable) dirtyable->MarkDirty();
		return c;
	}
	struct SInspectTarget {
		enum class EKind { Component, Program, System };
		std::string typeName;
		void* obj = nullptr;
		Six::SDirtyBase* dirtyable = nullptr;
		EKind kind = EKind::Component;
	};

	// ★ 拿到这个 C/P/S 挂在哪个实体上 —— 删除时要用它调 SEntity 的删除接口。
	static Six::SEntity* TargetOwner(const SInspectTarget& t) {
		switch (t.kind) {
		case SInspectTarget::EKind::Component: {
			auto* c = static_cast<Six::SComponent*>(t.obj);
			return c ? c->GetOwner() : nullptr;
		}
		case SInspectTarget::EKind::Program: {
			auto* p = static_cast<Six::SProgram*>(t.obj);
			return p ? p->GetOwner() : nullptr;
		}
		case SInspectTarget::EKind::System: {
			auto* s = static_cast<Six::SSystem*>(t.obj);
			return s ? s->GetOwner() : nullptr;
		}
		}
		return nullptr;
	}

	// ★ 记录"用户想删哪个" —— 三类各存各的, 免得互相串台。
	static void SetPendingDelete(const SInspectTarget& t) {
		switch (t.kind) {
		case SInspectTarget::EKind::Component:
			SEContext::Get().pendingDeleteComp = static_cast<Six::SComponent*>(t.obj);
			break;
		case SInspectTarget::EKind::Program:
			SEContext::Get().pendingDeleteProg = static_cast<Six::SProgram*>(t.obj);
			break;
		case SInspectTarget::EKind::System:
			SEContext::Get().pendingDeleteSys = static_cast<Six::SSystem*>(t.obj);
			break;
		}
	}
	static void ClearPendingDelete() {
		SEContext::Get().pendingDeleteComp = nullptr;
		SEContext::Get().pendingDeleteProg = nullptr;
		SEContext::Get().pendingDeleteSys = nullptr;
	}

	// ★ 真正把它从所属实体上摘掉。
	//   组件走 SEntity::DeleteComponent —— 里面会先调组件的 OnDestroy(),
	//   让组件自己把外部资源(音频句柄之类)放掉, 再由 unique_ptr 析构。
	static bool DeleteTarget(const SInspectTarget& t) {
		Six::SEntity* owner = TargetOwner(t);
		if (!owner) return false;
		switch (t.kind) {
		case SInspectTarget::EKind::Component:
			owner->DeleteComponent(static_cast<Six::SComponent*>(t.obj));
			owner->MarkDirty();      // ★ 删组件 -> 场景脏
			return true;
		case SInspectTarget::EKind::Program:
			owner->DeleteProgram(static_cast<Six::SProgram*>(t.obj));
			owner->MarkDirty();      // ★ 删程序 -> 场景脏
			return true;
		case SInspectTarget::EKind::System:
			owner->DeleteSystem(static_cast<Six::SSystem*>(t.obj));
			owner->MarkDirty();      // ★ 删系统 -> 场景脏
			return true;
		}
		return false;
	}

	static void DrawType(const SInspectTarget& t, const ImVec4& color) {
		const Six::SClassDesc* desc = Six::SGetRR().Find(t.typeName);
		// ★ PushID(obj): 同一个实体的不同 C/P/S 不会撞 ImGui ID
		ImGui::PushID(t.obj);
		PushHeaderColor(color);
		ImGui::SetNextItemAllowOverlap();
		const bool open = ImGui::TreeNodeEx(t.typeName.c_str(),
			ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed);
		PopHeaderColor();
		ImGui::SameLine(ImGui::GetWindowWidth() - 50.0f);
		ImGui::PushID("##delete");
		if (ImGui::SmallButton("X")) {
			SetPendingDelete(t);
			ImGui::OpenPopup("ConfirmDeleteType");
		}
		bool deleted = false;
		{
			Six::SEntity* owner = TargetOwner(t);
			const std::string ownerName = owner ? owner->GetName() : std::string("entity");
			const std::string msg = "Delete " + t.typeName + " from '" + ownerName + "'?";
			if (ShowConfirmDialog("ConfirmDeleteType", "Confirm", msg.c_str(), "Delete", "Cancel")) {
				deleted = DeleteTarget(t);
				ClearPendingDelete();
			}
		}
		ImGui::PopID();
		if (deleted) {
			// ★ 对象已经被删掉 -> 指针已悬垂, 不能再画它的属性
			ImGui::PopID();
			ImGui::TreePop();
			return;
		}
		if (!open) {
			ImGui::PopID();
			return;
		}
		if (desc && !desc->properties.empty()) {
			// ★ 两列: 字段名 | 值。属性表【不】要表头行。
			ImGui::BeginTable("props", 2,
				ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_SizingStretchProp |
				ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersOuter);
			ImGui::TableSetupColumn("Property", ImGuiTableColumnFlags_WidthFixed, 110.f);
			ImGui::TableSetupColumn("Value");
			for (const auto& p : desc->properties) {
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted(p.name.c_str());
				ImGui::TableNextColumn();
				// ★ ID 必须全局唯一: 不同组件可能有同名字段
				// ★ 值一改 -> 场景脏(沿父链冒泡到场景根)
				if (DrawProperty(p, t.obj, t.typeName + "." + p.name, t.dirtyable))
					if (auto* selEntity = SEContext::Get().selected) selEntity->MarkDirty();
			}
			ImGui::EndTable();
		}
		else {
			ImGui::TextDisabled("(no editable fields)");
		}
		ImGui::TreePop();
		ImGui::PopID();
	
	}

	static void SectionHeader(const char* title, const ImVec4& color) {
		const ImGuiStyle& style = ImGui::GetStyle();
		const float h = ImGui::GetFontSize() + style.FramePadding.y * 2.f;
		ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.f, 0.5f));
		ImGui::PushStyleColor(ImGuiCol_Button, color);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, color);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 1.f, 1.f, 1.f));
		ImGui::Button(title, ImVec2(ImGui::GetContentRegionAvail().x, h));
		ImGui::PopStyleColor(4);
		ImGui::PopStyleVar(1);
	}
	static void DrawSection(const char* title, const ImVec4& color,
	                        const std::vector<SInspectTarget>& targets) {
		SectionHeader(title, color);
		for (const auto& t : targets) {
			DrawType(t, color);
		}
	}

	void SEInspector::Render() {
		if (!m_open) return;
		if (!ImGui::Begin("Inspector", &m_open)) { ImGui::End(); return; }
		ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, 0.0f);
		if (SEContext::Get().currentDialog == SEDialogType::Deleteing) {
			if (ShowConfirmDialog("ConfirmDeleteEntity", "Confirm", "Are you sure you want to delete this entity?")) {
				// 用户点击了确认！
				auto* entToDelete = SEContext::Get().pendingDeleteETT;
				if (entToDelete) {
					if (SEContext::Get().selected == entToDelete) SEContext::Get().selected = nullptr;
					// ★ 必须在 Delete 之前标脏: Delete() 内部是 delete this,
					//   之后 entToDelete 就是野指针了。
					entToDelete->MarkDirty();
					entToDelete->Delete();
				}
				SEContext::Get().pendingDeleteETT = nullptr;
				SEContext::Get().currentDialog = SEDialogType::None;
			}
		}
		auto* sel = SEContext::Get().selected;
		if (!sel) {
			ImGui::TextUnformatted("(no selection)");
			ImGui::PopStyleVar(1);
			ImGui::End();
			return;
		}
		ImGui::TextUnformatted("Entity Name:");
		ImGui::SameLine(0.f,1.f);
		std::string name = sel->GetName();
		bool enable = sel->GetEnable();
		if(ImGui::InputText("##EntityName", &name)) {
			sel->SetName(name);
			sel->MarkDirty();          // ★ 改名 -> 场景脏
		}
		ImGui::TextUnformatted("Enable:");
		ImGui::SameLine(0.f, 1.f);
		if(ImGui::Checkbox("##EntityActive", &enable)) {
			sel->SetEnable(enable);
			sel->MarkDirty();          // ★ 改 Enable -> 场景脏
		}
		{
			std::vector<SInspectTarget> targets;
			for (auto* c : sel->GetComponents())
				targets.push_back({ c->GetName(), c, dynamic_cast<Six::SDirtyBase*>(c), SInspectTarget::EKind::Component });
			DrawSection("Components", kColorComponent, targets);
		}
		{
			std::vector<SInspectTarget> targets;
			for (auto* p : sel->GetPrograms())
				targets.push_back({ p->GetName(), p, dynamic_cast<Six::SDirtyBase*>(p), SInspectTarget::EKind::Program });
			DrawSection("Programs", kColorProgram, targets);
			
		}
		{
			std::vector<SInspectTarget> targets;
			for (auto* s : sel->GetSystems())
				targets.push_back({ s->GetName(), s, dynamic_cast<Six::SDirtyBase*>(s), SInspectTarget::EKind::System });
			DrawSection("Systems", kColorSystem, targets);
		}

		ImGui::PopStyleVar(1);
		if (ImGui::Button("Add ##Inspector", ImVec2(ImGui::GetContentRegionAvail().x, 0.f))) {
			ImGui::OpenPopup("Add CPS");
		}
		if (ImGui::BeginPopup("Add CPS")) {
			if(SEContext::Get().selected->GetType() != Six::SEntityType::Scene) {
				if (ImGui::BeginMenu("Add Component")) {
					auto& registry = Six::STypeRegistry::GetInstance();
					auto co = registry.GetAllComponentTypes();

					std::vector<std::string> classNames;
					classNames.reserve(co.size());
					for (const auto& pair : co) {
						classNames.push_back(pair.first);
					}
					std::sort(classNames.begin(), classNames.end());
					for (const auto& name : classNames) {
						if (ImGui::MenuItem(name.c_str())) {
							const auto* desc = Six::STypeRegistry::GetInstance().FindComponentType(name);
							if (!desc) {
								SIXLOG(Six::SLogLevel::Error, "Cannot find component type: " + name, "Editor");
								continue;
							}
							Six::SComponent* c = desc->factory(SEContext::Get().selected);
							if (c) SEContext::Get().selected->MarkDirty();   // ★ 加组件 -> 场景脏
						}
					}
					ImGui::EndMenu();
				}
				if (ImGui::BeginMenu("Add Program")) {
					auto& registry = Six::STypeRegistry::GetInstance();
					auto pr = registry.GetAllProgramTypes();

					std::vector<std::string> classNames;
					classNames.reserve(pr.size());
					for (const auto& pair : pr) {
						classNames.push_back(pair.first);
					}
					std::sort(classNames.begin(), classNames.end());
					for (const auto& name : classNames) {
						if (ImGui::MenuItem(name.c_str())) {
							const auto* desc = Six::STypeRegistry::GetInstance().FindProgramType(name);
							if (!desc) {
								SIXLOG(Six::SLogLevel::Error, "Cannot find program type: " + name, "Editor");
								continue;
							}
							Six::SProgram* p = desc->factory(SEContext::Get().selected);
							if (p) SEContext::Get().selected->MarkDirty();   // ★ 加程序 -> 场景脏
						}
					}
					ImGui::EndMenu();
				}
			}
			else{
				if (ImGui::BeginMenu("Add System")) {
					auto& registry = Six::STypeRegistry::GetInstance();
					auto sy = registry.GetAllSystemTypes();

					std::vector<std::string> classNames;
					classNames.reserve(sy.size());
					for (const auto& pair : sy) {
						classNames.push_back(pair.first);
					}
					std::sort(classNames.begin(), classNames.end());
					for (const auto& name : classNames) {
						if (ImGui::MenuItem(name.c_str())) {
							const auto* desc = Six::STypeRegistry::GetInstance().FindSystemType(name);
							if (!desc) {
								SIXLOG(Six::SLogLevel::Error, "Cannot find system type: " + name, "Editor");
								continue;
							}
							Six::SSystem* s = desc->factory(SEContext::Get().selected);
							if (s) SEContext::Get().selected->MarkDirty();   // ★ 加系统 -> 场景脏
						}
					}
					ImGui::EndMenu();
				}
			}
			ImGui::EndPopup();
		}
		ImGui::End();
	}
	REGISTER_PANEL(SEInspector, "Inspector");
}
