#include "Layout.h"

#include <map>
#include <vector>

namespace SixEditor {

	const SEGUILayout* SELayout::Find(const std::string& name) const {
		auto it = m_presets.find(name);
		return it == m_presets.end() ? nullptr : &it->second;
	}

	void SELayout::AddPreset(const std::string& name, const SEGUILayout& lay) {
		if (name.empty()) return;
		SEGUILayout copy = lay;
		copy.name = name;
		m_presets[name] = copy;
		if (m_current.name == name) {
			m_current = copy;
			m_needRebuild = true;
		}
	}

	void SELayout::DelPreset(const std::string& name) {
		m_presets.erase(name);
		if (m_current.name == name) {
			m_current = m_presets.empty() ? SEGUILayout{} : m_presets.begin()->second;
			m_needRebuild = true;
		}
	}

	ImGuiDir SELayout::DM2IGD(SELayoutDockMode m) {
		switch (m) {
		case SELayoutDockMode::Up:    return ImGuiDir_Up;
		case SELayoutDockMode::Down:  return ImGuiDir_Down;
		case SELayoutDockMode::Left:  return ImGuiDir_Left;
		case SELayoutDockMode::Right: return ImGuiDir_Right;
		default:                      return ImGuiDir_None;
		}
	}

	namespace {

		using ElemVec = std::vector<const SEGUILayoutElement*>;

		struct GroupBand {
			int group = 0;
			float ratio = 0.f;
			ElemVec items;
		};

		std::vector<GroupBand> BuildGroupBands(const ElemVec& items) {
			std::map<int, GroupBand> grouped;
			for (const auto* e : items) {
				GroupBand& b = grouped[e->group];
				b.group = e->group;
				b.ratio += e->ratio;
				b.items.push_back(e);
			}

			std::vector<GroupBand> out;
			out.reserve(grouped.size());
			for (auto& kv : grouped) {
				out.push_back(std::move(kv.second));
			}
			return out;
		}

		void DockTabs(ImGuiID node, const ElemVec& items) {
			if (node == 0) return;
			for (const auto* e : items) {
				if (!e->title.empty()) {
					ImGui::DockBuilderDockWindow(e->title.c_str(), node);
				}
			}
		}

		// 把一个方向的总 band 按 group 再分。
		// 同 group 的多个窗口 dock 到同一个 node -> 自动成为标签页。
		void LayoutGroupedBand(ImGuiID band, const ElemVec& items, float totalRatio) {
			if (band == 0 || items.empty()) return;

			const auto groups = BuildGroupBands(items);
			if (groups.empty()) return;

			float remain = totalRatio;
			ImGuiID cur = band;

			for (size_t i = 0; i < groups.size(); ++i) {
				const GroupBand& g = groups[i];
				ImGuiID node = cur;

				if (i + 1 < groups.size()) {
					const float frac = (remain > 0.f) ? (g.ratio / remain) : 1.f;
					// 在 band 内部上下切：前一个 group 在上，后面的在下
					node = ImGui::DockBuilderSplitNode(
						cur, ImGuiDir_Up, frac, nullptr, &cur);
				}

				DockTabs(node, g.items);
				remain -= g.ratio;
			}
		}

	} // namespace

	void SELayout::Apply(ImGuiID dockspaceId,
		const SEGUILayout& lay,
		const std::vector<std::string>& skipTitles)
	{
		// 1) 拆掉旧节点树
		ImGui::DockBuilderRemoveNode(dockspaceId);

		// 2) 建根节点。必须带 DockSpace flag，否则是浮动节点
		ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);

		// 3) 先给尺寸，否则 DockBuilderSplitNode 里 IM_ASSERT(size_avail > 0)
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);

		ElemVec left, right, up, down, center;
		float totalLeft = 0.f, totalRight = 0.f, totalUp = 0.f, totalDown = 0.f;

		auto isSkipped = [&skipTitles](const SEGUILayoutElement* e) {
			for (const auto& t : skipTitles) {
				if (t == e->title) return true;
			}
			return false;
			};

		for (const auto& e : lay.elements) {
			if (isSkipped(&e)) continue;

			switch (e.mode) {
			case SELayoutDockMode::Left:
				left.push_back(&e);
				totalLeft += e.ratio;
				break;
			case SELayoutDockMode::Right:
				right.push_back(&e);
				totalRight += e.ratio;
				break;
			case SELayoutDockMode::Up:
				up.push_back(&e);
				totalUp += e.ratio;
				break;
			case SELayoutDockMode::Down:
				down.push_back(&e);
				totalDown += e.ratio;
				break;
			case SELayoutDockMode::Center:
				center.push_back(&e);
				break;
			case SELayoutDockMode::Float:
				// 浮动窗口不归 DockBuilder 管
				break;
			}
		}

		ImGuiID centerId = dockspaceId;

		// --- X 轴：先左后右 ---
		if (!left.empty() && totalLeft > 0.f) {
			ImGuiID band = 0;
			ImGui::DockBuilderSplitNode(
				centerId, ImGuiDir_Left, totalLeft, &band, &centerId);
			LayoutGroupedBand(band, left, totalLeft);
		}

		if (!right.empty() && totalRight > 0.f) {
			const float avail = 1.0f - totalLeft;
			const float frac = (avail > 0.f) ? (totalRight / avail) : 1.f;

			ImGuiID band = 0;
			ImGui::DockBuilderSplitNode(
				centerId, ImGuiDir_Right, frac, &band, &centerId);
			LayoutGroupedBand(band, right, totalRight);
		}

		// --- Y 轴：先上后下（此时 centerId 高度仍是 100%） ---
		if (!up.empty() && totalUp > 0.f) {
			ImGuiID band = 0;
			ImGui::DockBuilderSplitNode(
				centerId, ImGuiDir_Up, totalUp, &band, &centerId);
			LayoutGroupedBand(band, up, totalUp);
		}

		if (!down.empty() && totalDown > 0.f) {
			const float avail = 1.0f - totalUp;
			const float frac = (avail > 0.f) ? (totalDown / avail) : 1.f;

			ImGuiID band = 0;
			ImGui::DockBuilderSplitNode(
				centerId, ImGuiDir_Down, frac, &band, &centerId);
			LayoutGroupedBand(band, down, totalDown);
		}

		// 中心窗口最后 dock 到最终的中心节点
		for (const auto* e : center) {
			if (!e->title.empty()) {
				ImGui::DockBuilderDockWindow(e->title.c_str(), centerId);
			}
		}

		ImGui::DockBuilderFinish(dockspaceId);
	}

} // namespace SixEditor