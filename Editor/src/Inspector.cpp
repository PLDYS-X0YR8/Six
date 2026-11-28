#include "Inspector.h"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <typeinfo>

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

	// ★ 通用反射绘制 —— 一个属性的值控件。
	//   两条通道:
	//     offset 通道(内联值: Float/Bool/Vec3/Quat) -> 直接改内存
	//     引用通道(Asset 等非内联值)                -> getRef 拿成员指针
	//   ★ label 由调用方给(必须全局唯一): 不同组件可能有同名字段,
	//     只用字段名做 ID 会撞车 —— 所以带上前缀 "类型名.字段名"。
	static void DrawProperty(const Six::SPropertyDesc& p, void* obj, const std::string& idPrefix) {
		const std::string lbl = "##" + idPrefix;

		// ---------- 引用通道(Asset) ----------
		if (p.attrType == Six::SReflectionAttrType::Func && p.getRef) {
			void* member = p.getRef(obj);
			if (!member) return;
			// shared_ptr<SMesh> / shared_ptr<SMaterial> -> 显示资产来自哪个文件
			const Six::SAsset* asset = nullptr;
			if (p.valueType && *p.valueType == typeid(std::shared_ptr<Six::SMesh>))
				asset = static_cast<std::shared_ptr<Six::SMesh>*>(member)->get();
			else if (p.valueType && *p.valueType == typeid(std::shared_ptr<Six::SMaterial>))
				asset = static_cast<std::shared_ptr<Six::SMaterial>*>(member)->get();

			if (!asset) {
				ImGui::TextDisabled("(none)");
				return;
			}
			// 路径很长, 单元格里会被裁掉 -> 完整路径放 tooltip
			ImGui::TextUnformatted(asset->GetPath().c_str());
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("%s", asset->GetPath().c_str());
			return;
		}

		// ---------- offset 通道(内联值) ----------
		//   ★ 偏移是相对【该类型自己的起点】算的。SComponent/SProgram/SSystem
		//     都是单一继承链的第一个基类, 所以 (SComponent*)obj + offset 正好对。
		void* addr = (char*)obj + p.offset;
		switch (p.type) {
		case Six::SReflectionType::Bool: {
			bool* v = (bool*)addr;
			ImGui::Checkbox(lbl.c_str(), v);
			break; }
		case Six::SReflectionType::Float:
		case Six::SReflectionType::UFloat: {
			float* v = (float*)addr;
			// ★ 数值控件占满 Value 列。
			//   DragScalarN 内部用 CalcItemWidth() 分宽度, 而它默认是【窗口宽的 65%】
			//   (不是单元格宽) -> 三个框只占一小半, 右边大片留白。
			//   SetNextItemWidth 覆盖成当前内容区宽 -> 三个分量正好平分整列。
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			ImGui::DragFloat(lbl.c_str(), v, 0.1f);
			break; }
		case Six::SReflectionType::Vec3: {
			glm::vec3* v = (glm::vec3*)addr;
			float tmp[3] = { v->x, v->y, v->z };
			ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
			if (ImGui::DragFloat3(lbl.c_str(), tmp, 0.1f))
				*v = glm::vec3(tmp[0], tmp[1], tmp[2]);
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
			}
			break; }
		case Six::SReflectionType::String:{
			std::string* s = (std::string*)addr;
			ImGui::InputText(lbl.c_str(), s);
			break;
		}
		case Six::SReflectionType::Char: {
			char* s = (char*)addr;
			ImGui::InputText(lbl.c_str(),s,1);
			break;
		}
		case Six::SReflectionType::UChar: {
			unsigned char* s = (unsigned char*)addr;
			char* tmp = (char*)s;
			if(ImGui::InputText(lbl.c_str(), tmp, 1)) s = (unsigned char*)tmp;
			break;
		}
		default:
			ImGui::TextDisabled("%s (unsupported)", p.name.c_str());
			break;
		}
	}

	static void DrawType(const std::string& typeName, void* obj, const ImVec4& color) {
		const Six::SClassDesc* desc = Six::SGetRR().Find(typeName);
		// ★ PushID(obj): 同一个实体的不同 C/P/S 不会撞 ImGui ID
		ImGui::PushID((void*)obj);
		PushHeaderColor(color);
		const bool open = ImGui::TreeNodeEx(typeName.c_str(),
			ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed |
			ImGuiTreeNodeFlags_SpanFullWidth);
		PopHeaderColor();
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
				DrawProperty(p, obj, typeName + "." + p.name);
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
	                        const std::vector<std::string>& names, const std::vector<void*>& objs) {
		SectionHeader(title, color);
		for (size_t i = 0; i < names.size(); ++i) {
			DrawType(names[i], objs[i], color);
		}
	}

	void SEInspector::Render() {
		if (!m_open) return;
		if (!ImGui::Begin("Inspector", &m_open)) { ImGui::End(); return; }

		// ★ IndentSpacing = 0: TreeNode 展开时会 TreePush -> Indent() 一次,
		//   默认缩进 21px -> 属性表格前面就有一大块空隙。
		//   Inspector 里 C/P/S 是平级的, 不需要层级缩进 -> 直接归零,
		//   表格左边缘就和组件框的左边缘对齐了。
		ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, 0.0f);

		auto* sel = SEContext::Get().selected;
		if (!sel) {
			ImGui::TextUnformatted("(no selection)");
			ImGui::PopStyleVar(1);
			ImGui::End();
			return;
		}

		// ★ 全部 C/P/S: 靠实体自己列举 + 反射表查属性
		//   不再硬编码任何类型 —— 以后加组件不用改 Inspector 一行。
		{
			std::vector<std::string> names;
			std::vector<void*> objs;
			for (auto* c : sel->GetComponents()) { names.push_back(c->GetName()); objs.push_back(c); }
			DrawSection("Components", kColorComponent, names, objs);
		}
		{
			std::vector<std::string> names;
			std::vector<void*> objs;
			for (auto* p : sel->GetPrograms()) { names.push_back(p->GetName()); objs.push_back(p); }
			DrawSection("Programs", kColorProgram, names, objs);
		}
		{
			std::vector<std::string> names;
			std::vector<void*> objs;
			for (auto* s : sel->GetSystems()) { names.push_back(s->GetName()); objs.push_back(s); }
			DrawSection("Systems", kColorSystem, names, objs);
		}

		ImGui::PopStyleVar(1);
		ImGui::End();
	}
}
