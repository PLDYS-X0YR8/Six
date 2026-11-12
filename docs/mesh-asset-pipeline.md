# SixEngine 网格资产管线 —— 完整实施方案（v2）

> 基于 2026-11-07 10:00 的代码状态。
> v2 变更：`merge:false` 的架构从「SMesh 内部多 draw group」改为 **「模型资产 + entity 父子层级」**（对齐 Unity FBX 导入器），GL 层因此**零改动**。
> 本文只描述设计，**不含任何已落地的改动**。

---

## 1. 决策摘要

| # | 决策 | 落地位置 |
|---|---|---|
| 1 | 去掉 `aiProcess_GenSmoothNormals`；法线矩阵求逆加 0 缩放保护 | `Core/Render/MeshLoader.cpp` |
| 2 | `merge` 字段保留，**同时支持 true / false**。`false` = **模型实例化成 entity 父子层级**（Unity 式） | 新增 `Core/Assets/Model.h/.cpp`、`Core/Scene/ModelInstance.h/.cpp` |
| 3 | `generateMaterial` **优先级高于** `material` | `Core/Render/Mesh.cpp`、`Core/Assets/Model.cpp` |
| 4 | `generateMaterial` 的纯色用**纯色贴图**承载（不是 vec4 成员） | `Core/Render/graphicObj/Material.*`、`Core/Platform/GL/graphicObj/GLTexture.*` |
| 5 | 资产文件加 `pivot` 字段，默认 `[0,0,0]` | `Core/Render/Mesh.cpp`、`Core/Render/MeshLoader.*` |
| 6 | **组件 / 程序 / 系统保持「同类型唯一」**，不做多实例；**不做 entity 克隆** | 现状不改（`Entity.h:28-32`） |

**v2 的关键收益**：`SMesh` / `S_GLMesh` / `Renderer` / `RenderAPI` **全部零改动**。

---

## 2. 为什么 `merge:false` 走 entity 层级（而不是 SMesh 内多 group）

### 2.1 引擎已具备的条件

```cpp
// Core/Scene/ECS/Transform.h:73-82   ★ 父子变换累积已经有了
glm::mat4 GetWorldMatrix() const {
    glm::mat4 localMatrix = GetMatrix();
    if (GetOwner()->GetParent()) {
        STransform* parentTransform = GetOwner()->GetParent()->GetComponent<STransform>();
        if (parentTransform) return parentTransform->GetWorldMatrix() * localMatrix;  // 父 * 子
    }
    return localMatrix;
}
```

```cpp
// Core/Scene/Entity.h:204-216   ★ 层级 API 齐全
SEntity* GetParent() const;
SEntity* GetChild(int index) const;
SEntity* GetChild(std::string name) const;
void SetParent(SEntity* p);
void AddChild(SEntity* c);
SEntity* CreateChild(const std::string& name, SEntityType type = SEntityType::GameObject);
std::vector<SEntity*> GetChildren() const;
```

```cpp
// Core/Scene/ECS/RenderRes.h:13   ★ 一个 entity 一个 (mesh, material) —— 天然匹配一个子网格
SRenderRes(std::shared_ptr<SMesh> mesh, std::shared_ptr<SMaterial> mat)
```

### 2.2 v1 方案（SMesh 内多 group）的问题

| 问题 | 说明 |
|---|---|
| 改 `SMesh` 内部结构 | `m_vertices/m_indices/m_layout/m_VAO...` 全部要塞进 `SSubMesh`，公开 API 和 GL 层都要动 |
| 材质绑定下沉到 Draw | `Renderer.cpp:80-92` 在 `material->Bind()` **之后**设 uniform；Draw 里换 shader → uniform 丢失 → 该组用单位矩阵渲染 |
| 只有一个变换 | 整个模型共用一个 transform，没法单独动某个子部件 |
| GL 层要写两套逻辑 | 合并模式 / 非合并模式 |

### 2.3 v2 方案（entity 层级）的对比

| | v1（SMesh 内多 group） | **v2（entity 层级）** |
|---|---|---|
| `SMesh` 结构 | 改（内部塞 N 组） | **不改** ✅ |
| `S_GLMesh` / VAO 管理 | 改（每组一套 GL 资源） | **不改** ✅ |
| `Renderer` / `SRenderCommand` | 改（材质兜底逻辑） | **不改** ✅ |
| `RenderSystem` | 改（一次提交多个 command） | **不改** ✅（每个 entity 一个 command，本来就是这样） |
| 材质归属 | 塞进 `SSubMesh`，绑定下沉 | **一个子 entity 一个 `SRenderRes`** ✅ 复用现成的一对一 |
| 变换 | 模型级唯一 | **节点级**（父动子动，子也能单独动）✅ |
| 多 shader 问题 | 存在（uniform 丢失） | **不存在**（每个 entity 是独立 command，Renderer 各自设 uniform）✅ |
| 与 Unity 心智模型 | 不一致 | **一致**（Model Prefab → GameObject 树）✅ |

**结论：v2 严格更优。** 唯一代价是要新增「模型资产」和「实例化」两个概念 —— 但这正是 Unity 的做法，也正是"父子物体"该有的样子。

---

## 3. 前置修复（不修的话父子物体不工作）

### 🔴 P1 · `RenderSystem` 只收集一层 children → 嵌套渲染对象被漏掉（**已实测确认**）

**实测**（`E:\Six\_debug_artifacts\ext_test\hierarchy_probe.cpp`，2026-11-07）：

```
scene->Filter        count = 1   (期望 3: Parent/Child/Grand)
scene children = 1 / parent children = 1 / child children = 1
parent->GetParent() == scene ? 1
child  world pos = (10.0 5.0 0.0)   (期望 10 5 0)
```

→ **层级数据结构正确、`STransform` 父子累积正确，坏的只有 `Filter` 那一层。**
→ `Filter` 只返回 Scene 的直接子节点（Parent），Child 和 Grand 全被漏掉。

```cpp
// Core/Scene/ECS/RenderSystem.cpp:9
auto renderEntities = m_owner->Filter([](const SEntity& e) {return e.HasComponent<SRenderRes>();});
```

`SEntity::Filter`（`Entity.h:172-185`）只遍历 `m_children` **一层**。

**后果**：Teapot 挂在 Scene 下、桌面挂在 Teapot 下 → `Filter` 找不到桌面 → **桌面永远不渲染**。

**修法**：给 `SEntity` 加递归版本，`RenderSystem` 改用它。

```cpp
// Core/Scene/Entity.h  (新增)
template <typename Predicate>
std::vector<SEntity*> FilterRecursive(Predicate predicate) {
    std::vector<SEntity*> res;
    for (auto& up : m_children) {
        if (!up) continue;
        if (predicate(*up)) res.push_back(up.get());
        // ★ 递归子节点
        auto sub = up->FilterRecursive(predicate);
        res.insert(res.end(), sub.begin(), sub.end());
    }
    return res;
}
```

```cpp
// Core/Scene/ECS/RenderSystem.cpp:9
auto renderEntities = m_owner->FilterRecursive([](const SEntity& e) {return e.HasComponent<SRenderRes>();});
```

⚠️ **不要改 `Filter` 本身** —— 它被别的 system 用着，改成递归会改变它们的行为。新增方法最安全。

### 🔴 P2 · `SEntity::Update()` 对 GameObject 不递归 children

```cpp
// Core/Scene/Entity.cpp:93-117  ★ 只有 Update 漏了
void SEntity::Update() {
    if (m_type == SEntityType::Scene)
    {
        for (size_t i = 0; i < m_systems.size(); i++)
        {
            if (m_systems[i] && m_systems[i]->IsEnable()) m_systems[i]->Update();
        }
        for (size_t i = 0; i < m_children.size(); i++)      // ★ 递归被关在 Scene 分支里!
        {
            if (m_children[i] && m_children[i]->IsEnable()) m_children[i]->Update();
        }
    }
    else {
        for (size_t i = 0; i < m_programs.size(); i++)
        {
            if (m_programs[i] && m_programs[i]->IsEnable()) m_programs[i]->Update();
        }
        // ★ 缺: 子节点的 Update 没被调用
    }
}
```

**三兄弟对照**（证明是笔误，不是有意设计）：

| | Scene 分支 | GameObject 分支 | children 递归位置 | |
|---|---|---|---|---|
| `Init()` | systems | programs | **if/else 外** `Entity.cpp:86-89` | ✅ |
| `End()` | systems | programs | **if/else 外** `Entity.cpp:130-133` | ✅ |
| `Update()` | systems **+ children** | programs | **Scene 分支内** `Entity.cpp:104-105` | ❌ |

`End()` 里那句注释写得很清楚：
```cpp
// ★ 跟 Init()/Update() 对称: 子节点上的 Program 也要 End()
```
→ 作者**以为** Update 是对称的，结果 Update 那处 children 循环被放进了 `if (m_type == Scene)` 里。

**后果**：Scene → 父 → 子 时，**子 entity 上的 Program（如 `YSpin`、`PlayerController`）永远不更新**。层级越深，最下面的 entity 越"死"。

**修法**：把递归提到 `if/else` 外面（和 `Init()`/`End()` 完全一致）。

```cpp
void SEntity::Update() {
    if (m_type == SEntityType::Scene) {
        for (size_t i = 0; i < m_systems.size(); i++) {
            if (m_systems[i] && m_systems[i]->IsEnable()) m_systems[i]->Update();
        }
    }
    else {
        for (size_t i = 0; i < m_programs.size(); i++) {
            if (m_programs[i] && m_programs[i]->IsEnable()) m_programs[i]->Update();
        }
    }
    // ★ 跟 Init()/End() 对称: 子节点上的 Program 也要 Update()
    //   原来这段被关在 Scene 分支里 -> GameObject 的子节点永远不更新
    for (size_t i = 0; i < m_children.size(); i++) {
        if (m_children[i] && m_children[i]->IsEnable()) m_children[i]->Update();
    }
}
```

⚠️ **行为变化提醒**：改完之后，**之前"不跑"的层内 program 现在会跑**。
现有场景都是一层（`SEditorApp.cpp` 里 Teapot/Table 都是 Scene 的直接子节点）→ 不受影响 ✅
但如果某处代码无意中依赖了"子节点 program 不跑"，改完会暴露出来 —— 这是修 bug 的正常代价，阶段 B 验收时留意。

### ✅ P3 · `Hierarchy` 面板 —— 已排除，不是问题

`Editor/src/Hierarchy.cpp:94-97` 的 `DrawEntityTree` **本来就是递归的**：

```cpp
if (opened) {
    for (auto* child : ent->GetChildren()) {
        DrawEntityTree(scn, child);      // ★ 递归
    }
    ImGui::TreePop();
}
```

→ 面板能显示任意层级的父子关系 ✅ **不需要改**。

> 这大概就是"之前试过好像没问题"的由来 —— **面板显示是对的，断的是渲染收集那一层**。
> 所以 Hierarchy 面板正常 ≠ 渲染正常，这两件事要分开验证。

---

## 4. 逐项设计

### 项 1 · assimp flags + 法线矩阵保护

#### 1.1 去掉 `aiProcess_GenSmoothNormals`

`Core/Render/MeshLoader.cpp:121`

```cpp
// 现状
unsigned int flags = aiProcess_Triangulate | aiProcess_GenSmoothNormals;

// 改成
// ★ 不加 aiProcess_GenSmoothNormals:
//   它会【替换】模型自带的法线成平滑版本, 把硬边模型的棱角磨圆。
//   glb 是共享顶点(450), obj 被 SplitByPolygonCount 拆成每三角形独立顶点(1524),
//   所以 obj 侥幸保住了硬边, glb 没有 —— 桌子的棱角会被磨成圆角。
//   缺法线的情况由下面的"面法线兜底"逻辑处理, 不需要 assimp 生成。
unsigned int flags = aiProcess_Triangulate;
```

**副作用检查**：顶点分裂数量由 `SplitByPolygonCount`（assimp 默认）决定，与 `GenSmoothNormals` 无关 → **顶点数应保持 450 / 1524 / 18960 不变**，实测验证。

#### 1.2 法线矩阵求逆保护

`Core/Render/MeshLoader.cpp:36`

```cpp
// 现状
glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(globalTransform)));

// 改成
// ★ 必须防 0 缩放: 行列式为 0 时 inverse 出 NaN -> 法线全 NaN -> 模型整个消失(不报错!)
glm::mat3 nm = glm::mat3(globalTransform);
const float det = glm::determinant(nm);
const glm::mat3 normalMatrix = (std::abs(det) > 1e-12f)
    ? glm::transpose(glm::inverse(nm))
    : glm::mat3(1.0f);
```

`<cmath>` 在 `spch.h` ✅

---

### 项 2 · `merge` 字段 —— 模型资产 + entity 层级

#### 2.1 资产类型拆分：`Mesh` vs `Model`

| `asset-type` | C++ 类型 | 内容 | `merge` 字段 |
|---|---|---|---|
| `"Mesh"` | `SMesh`（现有） | **一块**几何 + 一个材质 | 无意义（忽略） |
| `"Model"` | `SModel`（新增） | **一棵树**：node 层级 + N 块几何 + 各自材质 | **有意义** ✅ |

语义上和 Unity 对齐：`Mesh` ≈ MeshFilter 里的那个 mesh，`Model` ≈ 导入的 Model Prefab。

**为什么不让 `"Mesh"` 也支持 merge**：那要改 `SMesh` 内部结构（v1 方案的全部代价）。
如果坚持要用 `"Mesh"`，就需要把 Manager 的 creator 签名从 `std::function<std::shared_ptr<SAsset>()>` 改成带路径的版本，让 creator 自己读 json 决定返回 `SMesh` 还是 `SModel` —— 代价是"资产自己 Load"的模式被破坏。

> ✅ **已拍板（2026-11-07）：新增 `"Model"` 资产类型，`"Mesh"` 保持单块几何语义。**
> 落地：`SAssetsType` 加 `Model` 枚举值 + `SAssetsTypeName/FromName` 加 `"Model"` 互转 + Manager 注册 Model 的 creator。

#### 2.2 `SModel` 资产类型

新增 `Engine/src/Core/Assets/Model.h/.cpp`

```cpp
#pragma once
#include "spch.h"
#include "AssetsManager.h"
#include "Render/Mesh.h"
#include "Render/graphicObj/Material.h"
#include <glm/glm.hpp>

namespace Six {
    // ★ 模型资产: 一棵节点树 + N 块几何(各带自己的材质)。
    //   对应 Unity 导入的 Model Prefab —— 实例化后变成 entity 父子层级。
    //   资产类型 "Model"; "Mesh" 仍然是单块几何(SMesh)。
    class SIXAPI SModel : public SAsset {
    public:
        // ★ 一块几何(对应 aiScene 的 aiMesh)
        struct SSubMesh {
            std::shared_ptr<SMesh> mesh;
            std::shared_ptr<SMaterial> material;
        };
        // ★ 一个节点(对应 aiScene 的 aiNode) —— 直接拥有挂在它上面的几何。
        //   不另开一个平行的 subMeshes 数组 + meshIndices 间接索引:
        //   数据挨着放, 遍历时不用查间接索引, 和 aiScene 的结构一致。
        struct SNode {
            std::string name;
            glm::mat4 localTransform = glm::mat4(1.f);   // ★ 相对父节点的局部变换
            std::vector<SSubMesh> subMeshes;              // ★ 挂在这个节点上的几何
            std::vector<int> children;                    // 子节点下标
        };

        std::vector<SNode> nodes;         // nodes[0] 是根

        // ★ 建空壳工厂
        static std::shared_ptr<SModel> Create();
        // ★ 资产自己读盘
        SAsset* Load(SPath& path) override;
    };
}
```

#### 2.3 `merge` 的两种语义

| 值 | 载入结果 | 实例化结果 | draw call |
|---|---|---|---|
| `true`（默认） | node 树**拍平**：所有几何合并进**根节点的 `subMeshes`**（1 块 `SMesh`），材质取第一个 | **1 个 entity** | 1 |
| `false` | node 树**保留**：每个 aiMesh 一块 `SMesh`，各自挂在所属 node 的 `subMeshes` 里 | **entity 树**（node → entity，几何 → 子 entity） | N（每块几何一次） |

**`merge:true` 的实现**：把 node 树的全局变换全部烘进顶点（现有 `ProcessNodeInternal` 的行为），几何全塞进一个 `SMesh`。
**`merge:false` 的实现**：每个 aiMesh 单独一个 `SMesh`，顶点用该 aiMesh **所在 node 的全局变换**（这样 entity 层级只需要承载**相对**变换）。

⚠️ **关键细节**：`merge:false` 时，节点变换要拆成「相对父节点的局部变换」存进 `SNode::localTransform`。
- 现在的 `ProcessNodeInternal` 算的是 `globalTransform = parent * local`
- 改成同时输出 `localTransform`（节点自己的）和 `globalTransform`（累积的）
- `merge:true` 用 global；`merge:false` 用 local（entity 层级自己会累积）✅

#### 2.4 通用实例化 API（新增，引擎层）

新增 `Engine/src/Core/Scene/Instantiate.h/.cpp` —— **不叫 `ModelInstance`**：入口是通用的，
以后 Scene / Prefab / Entity / AssetHandle 都走它。

```cpp
#pragma once
#include "spch.h"
#include "Core/Assets/AssetsManager.h"

namespace Six {
    class SEntity;

    // ★ 通用实例化: 把资产变成场景里的 entity。
    //   派发点 = SAsset::Instantiate 虚函数 —— 资产自己决定怎么实例化:
    //     SModel        -> 按 node 树建 entity 层级
    //     SPrefab(以后) -> 建预制体
    //     SSceneAsset(以后) -> 建场景副本
    //   ★ 以后加新资产类型只加类型 + 覆盖虚函数, 这个入口一个字不用改。
    //
    //   ★ 刻意【不】提供 entity -> entity 的克隆:
    //     组件/程序/系统一律"同类型唯一"(见下面"单例约束"),
    //     克隆要牵扯到每一种组件/程序类型的复制方式, 收益不抵成本。
    //     需要"摆两个一样的物体"时, 用同一个 Model 资产实例化两次就行。
    SIXAPI SEntity* Instantiate(SEntity* parent, const SAssetsHandle& handle, const std::string& name = "");
    SIXAPI SEntity* Instantiate(SEntity* parent, const std::shared_ptr<SAsset>& asset, const std::string& name = "");
}
```

**资产侧的派发点**（`Core/Assets/AssetsManager.h`）：

```cpp
class SIXAPI SAsset {
public:
    ...
    // ★ 这个资产能不能实例化成场景实体?
    //   默认不支持(返回 nullptr); SModel / 以后的 SPrefab 覆盖它。
    //   ★ 只前置声明 SEntity, 不需要 include Scene/Entity.h -> 无循环。
    //   ⚠️ 这会改 SAsset 的 vtable 布局 -> 外部项目如果继承了 SAsset 需要重编译。
    //     (引擎还在 0.1.0 开发期, ABI 稳定性不是当前约束)
    virtual SEntity* Instantiate(SEntity* parent, const std::string& name) { return nullptr; }
};
```

**实现要点**：

```cpp
// ---- 资产 -> entity 树 ----
namespace {
    // ★ mat4 -> (position, rotation, scale)
    //   glTF 的节点变换是 mat4, 而 STransform 存 pos/quat/scale, 要拆开
    void DecomposeTransform(const glm::mat4& m, glm::vec3& pos, glm::quat& rot, glm::vec3& scl) {
        pos = glm::vec3(m[3]);
        glm::mat3 r = glm::mat3(m);
        scl = glm::vec3(glm::length(r[0]), glm::length(r[1]), glm::length(r[2]));
        // ★ 负缩放(镜像)在 length 里丢符号 -> 单独判
        if (glm::dot(r[0], glm::vec3(1,0,0)) < 0) scl.x = -scl.x;
        if (glm::dot(r[1], glm::vec3(0,1,0)) < 0) scl.y = -scl.y;
        if (glm::dot(r[2], glm::vec3(0,0,1)) < 0) scl.z = -scl.z;
        r[0] /= scl.x; r[1] /= scl.y; r[2] /= scl.z;
        rot = glm::quat_cast(r);
    }

    // ★ 模型树 -> entity 树
    SEntity* BuildModelNode(SEntity* parent, const SModel& model, int nodeIndex) {
        const auto& node = model.nodes[nodeIndex];
        SEntity* e = parent->CreateChild(node.name.empty() ? "Node" : node.name);
        auto* t = e->CreateComponent<STransform>();
        glm::vec3 pos, scl; glm::quat rot;
        DecomposeTransform(node.localTransform, pos, rot, scl);
        t->position = pos; t->rotation = rot; t->scale = scl;

        // ★ 该节点挂的每块几何 -> 一个子 entity(各带自己的材质)。
        //   必须拆开: SEntity::CreateComponent 同类型只允许存在一个
        //   (Entity.h:28-32 命中已存在就返回), 所以一个 entity 只能有一个 SRenderRes。
        for (const auto& sub : node.subMeshes) {
            if (!sub.mesh) continue;
            SEntity* se = e->CreateChild(node.name + "_" + std::to_string(&sub - &node.subMeshes[0]));
            se->CreateComponent<Six::STransform>();          // 局部变换 = 单位阵
            se->CreateComponent<SRenderRes>(sub.mesh, sub.material);
        }

        for (int ci : node.children) BuildModelNode(e, model, ci);
        return e;
    }
}

// ---- 公开入口 ----
SEntity* Instantiate(SEntity* parent, const std::shared_ptr<SAsset>& asset, const std::string& name) {
    if (!parent || !asset) return nullptr;
    // ★ 资产自己决定怎么实例化(SModel 覆盖了 SAsset::Instantiate)
    return asset->Instantiate(parent, name);
}

SEntity* Instantiate(SEntity* parent, const SAssetsHandle& handle, const std::string& name) {
    if (!parent || !handle.IsValid()) return nullptr;
    auto& mgr = SAssetsManager::GetInstance();
    auto asset = mgr.GetAssetAs<SAsset>(handle.uuid);
    if (!asset) {
        std::cerr << "[Instantiate] 资产句柄无效: uuid=" << handle.uuid << std::endl;
        return nullptr;
    }
    return Instantiate(parent, asset, name);
}
```

**`SModel` 侧覆盖派发点**（`Core/Assets/Model.h/.cpp`）：

```cpp
// Model.h
SAsset* Load(SPath& path) override;
SEntity* Instantiate(SEntity* parent, const std::string& name) override;   // ★ 覆盖派发点

// Model.cpp
SEntity* SModel::Instantiate(SEntity* parent, const std::string& name) {
    if (nodes.empty()) return nullptr;
    // ★ merge=true: 拍平后只剩根节点 + 一块几何 -> 直接 1 个 entity(不拆子层)
    if (nodes.size() == 1 && nodes[0].children.empty() && nodes[0].subMeshes.size() == 1) {
        SEntity* e = parent->CreateChild(name.empty() ? "Model" : name);
        e->CreateComponent<STransform>();
        const auto& sub = nodes[0].subMeshes[0];
        if (sub.mesh) e->CreateComponent<SRenderRes>(sub.mesh, sub.material);
        return e;
    }
    // ★ merge=false: 按 node 树递归
    return BuildModelNode(parent, *this, 0);
}
```

#### 2.4.1 单例约束（组件 / 程序 / 系统一律同类型唯一）

**保持现状，一个字都不改**：

```cpp
// Entity.h:28-32 (Component) / 76-92 (System) / 124-138 (Program)
for (auto& com : m_components) {
    if (com->is<T>()) {
        return static_cast<T*>(com.get());   // ★ 命中已存在就返回, 不新建第二个
    }
}
```

这条约束**正好支撑 `merge:false` 的层级方案**：

| 约束 | 后果 | 对应做法 |
|---|---|---|
| 一个 entity 只能有 1 个 `SRenderRes` | 一个 node 挂多块几何时**必须拆成多个 entity** | 见 2.4 的 `BuildModelNode` —— 每块几何一个子 entity |
| 一个 entity 只能有 1 个 `STransform` | 节点变换天然是"一棵树"而不是"一串平级值" | node 层级 = entity 层级 ✅ |

> 明确**不做**：支持同类型多实例（`AddComponent` / `GetComponents<T>()` 那套）。
> 理由：`STransform` 在引擎里到处在用（`Transform.h:76`、`RenderSystem.cpp:16`、`Inspector.cpp:22`…），
> 一旦"取哪个"变 ambiguous，世界矩阵会取错 → 物体位置乱。收益（多材质 mesh）已被 entity 层级方案覆盖。

⚠️ `SRenderRes` 的构造是 `SRenderRes(shared_ptr<SMesh>, shared_ptr<SMaterial>)` ✅ 正好。

⚠️ **`STransform` 的 scale 是 vec3**，`glm::quat` 存在 ✅（`Transform.h:15`）。

⚠️ **`SEntity::CreateChild` 要求 `m_type != Scene`**（`CreateComponent` 在 Scene 类型下返回 nullptr）→ 根 entity 要是 GameObject ✅。

#### 2.5 使用方式

```cpp
// Editor/Sandbox 侧 —— 通用入口, 资产类型自己决定怎么实例化
auto& mgr = Six::SAssetsManager::GetInstance();
auto h    = mgr.LoadAsset(Six::SPath("//table.sixasset.json"));
auto root = Six::Instantiate(GetActiveScene(), h, "Table");
if (root) {
    auto t = root->GetComponent<Six::STransform>();
    t->position = glm::vec3(0.f, 0.2056f, 0.f);   // ★ 抬到地面(见项 5)
}
```

> 要"摆两个一样的桌子" → 用同一个资产实例化两次:
> ```cpp
> Six::Instantiate(scene, h, "Table_A");
> Six::Instantiate(scene, h, "Table_B");
> ```

Hierarchy 面板里会看到 `Table → 桌腿 / 桌面` 这样的树 ✅。

#### 2.6 merge:true 时 `SModel` 只有 1 个 node + 1 个 subMesh

`merge:true` 拍平后，node 树只剩根节点，几何全在根上 → 实例化出 1 个 entity ✅ **和现在的 Mesh 资产行为一致**。

### 2.7 ⚠️ 坐标系：glTF 的节点变换必须应用，但 `table.glb` 这个文件有问题

**实测（2026-11-07）**：assimp 给的节点树里，`table.glb` 的两个节点都带一个**绕 Z 轴 -90°** 的旋转：

```
ROOT       T = 单位阵
  柱体       T = [ 0  1  0  0 | -1  0  0  0 | 0 0 1 0 | 0 0 0 1 ]   ← 绕 Z -90°
  柱体.001   T = 同上
table.obj   T = 单位阵 / 子节点全单位阵 ✅
teapot.obj  T = 单位阵 / 子节点全单位阵 ✅
```

而 GLB 的**原始 accessor 数据已经是 Y-up**（直接读 BIN chunk 验证）：

```
mesh[0] (桌面)  X[-1,1]           Y[-0.2056, 0.1043]  Z[-1,1]
mesh[1] (桌腿)  X[-0.2315,0.2315] Y[0.1038, 1.7038]   Z[-0.2336,0.2336]
合起来 Y[-0.2056, 1.7038] = 高度在 Y ✅
```

→ **数据已经转成 glTF 规范的 Y-up 了，节点上那个绕 Z -90° 是 Blender 导出器的重复转换**（场景 up-axis = X 时加的补偿）。
→ 再应用一次 → **X-up** → 引擎（Y-up）里桌子会**躺着**。

**引擎侧不用改** —— 按 glTF 规范应用节点变换是对的。**问题在文件**。

| 方案 | 说明 |
|---|---|
| **A（推荐）** | 重新导出 `table.glb`（Blender 里把 up-axis 设成 **Y**），或**直接用 `table.obj`**（节点变换是单位阵，Y-up ✅） |
| B | 引擎加"上轴修正"字段（如 `"upAxis": "Y"` 强制忽略 up-axis 补偿旋转）—— 只在确实有一批 X-up 导出文件时才值得 |

**判据**：`obj` 路径一直是对的（`table.obj` 解析出 `Y[-1.704, 0.206]` 和原始数据完全一致 ✅）。

> ⚠️ 另外查到：之前带 `aiProcess_GenSmoothNormals` 时 assimp **会丢弃 glTF 的节点变换**（顶点数不变但变换没了），
> 所以当时"看起来 Y-up 正确"其实是**侥幸** —— 旋转被丢掉而不是被正确处理。
> **去掉该 flag 才是对的**（保留硬边 + 保留节点变换），X-up 的锅要归给文件。

**硬边验收**（去掉 `GenSmoothNormals` 后仍保留）：同一模型，glb 有 **320** 个独特法线、obj 有 **256** 个 —— 量级一致 ✅
（若被磨圆，450 个共享顶点的法线会塌缩成几十个）。

---

### 项 3 · `generateMaterial` 优先级高于 `material`

材质解析统一走一个函数（`Mesh` 和 `Model` 共用）：

```cpp
// Core/Assets/AssetMaterial.h  (新增, 或放 Material.h 里)
namespace Six {
    // ★ 按优先级解析材质:
    //   generateMaterial=true  -> 从模型文件(assimp)生成
    //   否则 material 字段非空 -> 用指定的材质资产
    //   否则                    -> 引擎默认材质
    SIXAPI std::shared_ptr<SMaterial> ResolveMaterial(const Json& items, const SPath& modelPath,
                                                      int aiMaterialIndex, bool needGenerate);
}
```

```cpp
const bool genMat = items.value("generateMaterial", false);
const std::string matRef = items.value("material", std::string());

if (genMat) {
    material = GenerateMaterialFromModel(scene, aiMaterialIndex, defaultShader);
} else if (!matRef.empty()) {
    // 从 SAssetsManager 加载材质资产
    auto& mgr = SAssetsManager::GetInstance();
    const SPath mp(matRef);
    const auto handle = mgr.LoadAsset(mp);
    material = mgr.GetAssetAs<SMaterial>(handle.uuid);
} else {
    material = SMaterial::MakeDefault();     // ★ 新增无参重载
}
```

**`SMaterial::MakeDefault()` 无参重载**（现在只有 `MakeDefault(const shared_ptr<SShader>&)`）：
内部用 `SShader::Create("#Shader/DefaultShader.vert", "#Shader/DefaultShader.frag")` + 7 张默认贴图。
`#` 前缀现在 `SPath` 已支持 ✅。

**`merge:false` 下的自然结果**：每个子网格按**自己的 aiMaterial** 生成材质 → 绿色桌腿 / 灰白桌面 ✅ **这正是 Unity 的行为**，也是 v2 架构的额外收益。

---

### 项 4 · `generateMaterial` 的实现（纯色贴图）

#### 4.1 Shader 约定：材质参数走贴图，不走 uniform

`Engine/builtins/Shader/DefaultShader.frag`：

```glsl
vec3  albedo = texture(uAlbedo, texCoord).rgb * texture(uMask, texCoord).r;   // ★ 乘了 mask
float metal  = texture(uMetallic,  texCoord).r;
float rough  = texture(uRoughness, texCoord).r;
float ao     = texture(uAO,        texCoord).r;
vec3  nT     = texture(uNormal,    texCoord).rgb * 2.0 - 1.0;
```

**`SMaterial` 里的 `metallicFactor` / `roughnessFactor` / `normalScale` / `aoStrength` / `uvScale` / `uvOffset`，shader 根本不读。**

→ `generateMaterial` **不可能**只填标量成员生效，**必须生成贴图**：

| uniform | 来源 | 必须给 |
|---|---|---|
| `uAlbedo` | `texture(uAlbedo).rgb` | 纯色贴图（`baseColorFactor` 的 RGB） |
| `uMask` | `texture(uMask).r`，**乘在 albedo 上** | **纯白 1×1** —— 不给就把 albedo 调暗 |
| `uMetallic` | `texture(uMetallic).r` | 灰度 1×1（`metallicFactor`） |
| `uRoughness` | `texture(uRoughness).r` | 灰度 1×1（`roughnessFactor`） |
| `uAO` | `texture(uAO).r` | 纯白 1×1（AO = 1） |
| `uNormal` | `texture(uNormal).rgb * 2 - 1` | 平坦法线 1×1 = `(128,128,255)` |
| `uHeight` | 未被采样 | 可不给 |

**结论：每个材质要 6 张 1×1 贴图。**

#### 4.2 新增贴图入口

`Core/Render/graphicObj/Texture.h`

```cpp
class SIXAPI STexture {
public:
    static STexture* Create(const std::filesystem::path& filepath);
    // ★ 从内存像素创建(纯色贴图用这个)
    static STexture* CreateFromData(int w, int h, int channels, unsigned char* data);
    // ★ 1x1 纯色(RGBA)
    static STexture* CreateFromColor(const glm::vec4& color);
    // ★ 1x1 灰度(取 r 通道)
    static STexture* CreateFromScalar(float v);
    ...
};
```

`Core/Platform/GL/graphicObj/GLTexture.cpp`

```cpp
S_GLTexture* S_GLTexture::CreateFromData(int w, int h, int c, unsigned char* data) {
    return new S_GLTexture(w, h, c, data);
}
S_GLTexture* S_GLTexture::CreateFromColor(const glm::vec4& col) {
    auto* d = new unsigned char[4];
    d[0] = (unsigned char)(std::clamp(col.r, 0.f, 1.f) * 255.f + 0.5f);
    d[1] = (unsigned char)(std::clamp(col.g, 0.f, 1.f) * 255.f + 0.5f);
    d[2] = (unsigned char)(std::clamp(col.b, 0.f, 1.f) * 255.f + 0.5f);
    d[3] = (unsigned char)(std::clamp(col.a, 0.f, 1.f) * 255.f + 0.5f);
    return new S_GLTexture(1, 1, 4, d);
}
```

#### 4.3 ⚠️ 修 `m_data` 泄漏（顺带）

```cpp
// Core/Platform/GL/graphicObj/GLTexture.cpp:54  现状
S_GLTexture::~S_GLTexture() { if (m_id) glDeleteTextures(1, &m_id); }
// ★ m_data 从来没释放 —— stbi_load 的 malloc 内存一直漏
```

⚠️ **释放方式必须统一**：`stbi_load` 用 `malloc`，`CreateFromData` 用 `new[]` → `delete[]` 对 malloc 内存是 UB。

**修法**：`Create(filepath)` 里把 stbi 的数据拷进 `new unsigned char[]`，析构统一 `delete[]`。

```cpp
S_GLTexture* S_GLTexture::Create(const std::filesystem::path& filepath) {
    int w, h, c;
    unsigned char* data = stbi_load(filepath.string().c_str(), &w, &h, &c, 0);
    if (!data) return nullptr;
    // ... Flip Y ...
    // ★ 拷进 new[] 缓冲, 统一由析构 delete[] 释放(stbi 用的是 malloc, 不能直接 delete)
    const size_t bytes = (size_t)w * h * c;
    auto* owned = new unsigned char[bytes];
    std::memcpy(owned, data, bytes);
    stbi_image_free(data);
    return new S_GLTexture(w, h, c, owned);
}
```

#### 4.4 1×1 贴图缓存

每个材质 6 张 1×1 贴图 → 纯白 / 平坦法线这类会被**大量重复创建**。

新增 `Engine/src/Core/Render/graphicObj/TextureCache.h/.cpp`

```cpp
namespace Six {
    // ★ 1x1 纯色/灰度贴图缓存: 纯白、平坦法线这类会被大量重复创建。
    //   key = RGBA 8bit。
    class SIXAPI STextureCache {
    public:
        static STextureCache& Get();
        std::shared_ptr<STexture> GetOrCreate(const unsigned char rgba[4]);
        // ★ 必须在 GL context 销毁前调
        void Clear();
    private:
        std::unordered_map<uint32_t, std::shared_ptr<STexture>> m_cache;
    };
}
```

```cpp
albedo     = cache.GetOrCreate({r, g, b, 255});        // baseColorFactor
mask       = cache.GetOrCreate({255, 255, 255, 255});  // ★ 必须给白
metallic   = cache.GetOrCreate({m, m, m, 255});        // metallicFactor
roughness  = cache.GetOrCreate({rr, rr, rr, 255});    // roughnessFactor
AO         = cache.GetOrCreate({255, 255, 255, 255});
normal     = cache.GetOrCreate({128, 128, 255, 255});  // 平坦法线
```

⚠️ **释放时机**：缓存持有 `shared_ptr<STexture>` → 必须在 GL context 销毁前释放。
→ `SAssetsManager::Clear()` 里一并 `STextureCache::Get().Clear()` ✅
（`~SApplication` 里 `Clear()` 在 `delete m_window` **之前** ✅ 顺序已正确）

#### 4.5 aiMaterial → SMaterial 字段映射

| aiMaterial key | 类型 | 映射到 |
|---|---|---|
| `AI_MATKEY_BASE_COLOR` | `aiColor4D` | albedo 纯色贴图（rgb），a 忽略（引擎无 alpha 通道） |
| `AI_MATKEY_METALLIC_FACTOR` | float | metallic 灰度贴图 |
| `AI_MATKEY_ROUGHNESS_FACTOR` | float | roughness 灰度贴图 |
| `AI_MATKEY_COLOR_DIFFUSE` | `aiColor4D` | 老格式 fallback（`BASE_COLOR` 缺失时用） |
| `AI_MATKEY_COLOR_SPECULAR` | `aiColor4D` | **引擎无槽位 → 忽略** |
| `AI_MATKEY_EMISSIVE_COLOR` | `aiColor3D` | **引擎无槽位 → 忽略**（记日志） |
| `AI_MATKEY_NORMAL` | 贴图路径 | 引擎的 normal 也是切线空间贴图 → 可直接用（**第二版**） |

⚠️ **glTF 内嵌贴图**：assimp 会把 glb 里的贴图解到临时文件，路径不可控 → **第一版只支持纯色材质**（本例的 table.glb 正好 0 张贴图 ✅）。有贴图的 glTF 走 `material` 字段指定外部材质资产。

⚠️ **sRGB**：现有贴图用 `GL_RGBA` 内部格式（非 `GL_SRGB8_ALPHA8`）→ 采样不做线性化 → 纯色贴图写入 sRGB 数值后**显示值正确** ✅（物理不严谨但视觉对）。

---

### 项 5 · `pivot` 字段

#### 5.1 字段定义

```json
{
    "asset-name": "table",
    "asset-type": "Model",
    "items": {
        "mesh": "#Mesh/table.glb",
        "material": "//mat1.sixasset.json",
        "generateMaterial": true,
        "merge": false,
        "scaleFactor": 1,
        "pivot": [0, 0, 0]
    }
}
```

**语义**：模型的**缩放中心**，在**模型最终局部空间**（节点变换之后）。
**作用**：导入期缩放绕 pivot 进行 —— `p' = pivot + (p - pivot) * scale`
**默认值** `[0,0,0]` → 绕原点缩放（**与现在行为完全一致** ✅ 不破坏已有资产）

#### 5.2 实现

`Core/Render/Mesh.cpp` / `Core/Assets/Model.cpp` — 读 pivot：

```cpp
glm::vec3 pivot(0.f);
if (items.contains("pivot")) {
    const auto& a = (*items)["pivot"];
    if (a.is_array() && a.size() >= 3)
        pivot = glm::vec3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>());
}
```

`Core/Render/MeshLoader.cpp` — 应用：

```cpp
// ★ 绕 pivot 缩放: p' = pivot + (p - pivot) * scale
outVertices.push_back((pos.x - pivot.x) * scale + pivot.x);
outVertices.push_back((pos.y - pivot.y) * scale + pivot.y);
outVertices.push_back((pos.z - pivot.z) * scale + pivot.z);
```

⚠️ `pivot` 要一路传到 `ProcessNodeInternal`（它现在已有 `scale` 参数）。

#### 5.3 pivot ≠ 落地

⚠️ **重要区分**：`pivot` 是"缩放中心"，**不能解决"桌子陷进地面"**。

`table.glb` 的 bbox 是 `Y[-0.2056, 1.7038]` —— 底在 **-0.2056**，缩放绕原点时底面位置不变 → 桌子仍然陷 0.2。

| 办法 | 是否解决 | 说明 |
|---|---|---|
| pivot 填 bbox 底面 `[0,-0.2056,0]` | ❌ | 绕 pivot 缩放时 pivot 自己不动，底面位置不变 |
| entity 的 transform 调 Y | ✅ **推荐** | `transform->position.y = 0.2056`，零引擎改动 |
| 另加 `offset` 字段 | ✅ | 导入期平移 `p' = p + offset`，需要时再加 |

**方案选 entity transform**（见 2.5 的示例代码）。

#### 5.4 完整枢轴（运行时旋转）—— 第二版可选

要"绕 pivot 旋转"需要：`SMesh` 存 pivot + `DefaultShader.vert` 加 `uniform vec3 uPivot` + Renderer 设 uniform。
正确公式：`world = R·S·(v - pivot) + T + pivot`。
**本次不做** —— pivot 只作用于导入期 scale。

---

## 5. 资产文件最终字段表

```jsonc
{
    "asset-name": "table",          // 分组/显示名
    "asset-type": "Model",          // "Model"=模型(有节点树, merge 有意义) / "Mesh"=单块几何
    "items": {
        "mesh": "#Mesh/table.glb",  // 必填: 模型文件(#=引擎内置, //=项目资源, 相对=项目根)
        "material": "//mat1.sixasset.json",  // 可选: 材质资产
        "generateMaterial": false,  // 可选: true 时从模型文件生成材质(优先级高于 material)
        "merge": false,             // 可选: true=拍平成 1 块几何 / false=保留节点树(→ entity 层级)
        "scaleFactor": 1.0,         // 可选: 整体缩放
        "pivot": [0, 0, 0]          // 可选: 缩放中心(模型最终局部空间)
    }
}
```

**材质优先级链**：`generateMaterial` > `material` > 引擎默认材质

**未知字段**：目前 nlohmann 不报错 → 未知 key 被静默忽略。
**建议**：载入时校验 items 的 key 集合，遇到不认识的打 warning（避免再次出现"写了但不生效"）。

---

## 6. 影响文件清单（v2）

| 文件 | 改动 | 涉及项 |
|---|---|---|
| `Core/Scene/Entity.h/.cpp` | 加 `FilterRecursive`；`Init/Update` 递归 children | **P1, P2** |
| `Core/Scene/ECS/RenderSystem.cpp` | `Filter` → `FilterRecursive` | **P1** |
| `Core/Render/MeshLoader.h/.cpp` | flags、inverse 保护、**输出 node 树 + 多子网格**、pivot 参数 | 1, 2, 5 |
| `Core/Render/Mesh.h/.cpp` | `scaleFactor` / `pivot` / `generateMaterial` 读取；未知字段校验 | 3, 5 |
| **新增** `Core/Assets/Model.h/.cpp` | `SModel` 资产类型（node 树 + 子网格 + 材质）+ 覆盖 `SAsset::Instantiate` | 2 |
| **新增** `Core/Scene/Instantiate.h/.cpp` | 通用实例化入口（按资产类型派发） | 2 |
| **新增** `Core/Render/graphicObj/TextureCache.h/.cpp` | 1×1 贴图缓存 | 4 |
| `Core/Render/graphicObj/Texture.h` | `CreateFromData` / `CreateFromColor` / `CreateFromScalar` | 4 |
| `Core/Platform/GL/graphicObj/GLTexture.h/.cpp` | 上述实现 + **`m_data` 泄漏修复** | 4 |
| `Core/Render/graphicObj/Material.h/.cpp` | `MakeDefault()` 无参重载 | 3 |
| `Core/Assets/AssetsManager.cpp` | `Clear()` 里顺带清贴图缓存 | 4 |
| `Engine.vcxproj(.filters)` | 新增 3 个文件的编译条目 | 2, 4 |
| `Editor/assets/table.sixasset.json` | 新增（`asset-type` 改成 `Model`） | — |
| `Engine/builtins/Mesh/` | `table.glb` / `table.obj` / `table.mtl`（已有 ✅） | — |

**明确不改** ✅：`Core/Platform/GL/GLMesh.*`、`Core/Render/Renderer.*`、`Core/Render/RenderAPI.*`、`Core/Scene/ECS/RenderRes.*`、`Engine/builtins/Shader/*`、`Editor/src/SEditorApp.cpp`（除新增模型实例化调用外）

---

## 7. 实施阶段

### 阶段 A · 项 1（无歧义，可立即做）
改 2 处 → 编译 → probe 顶点数应不变（450 / 1524 / 18960）→ Editor 实跑截图确认棱角没变圆。

### 阶段 B · 前置修复 P1/P2（独立 bug，优先级高）
`FilterRecursive` + `Init/Update` 递归 → 造一个"Scene → 父 → 子(带 SRenderRes + YSpin)"的测试场景，确认子物体**既渲染又动**。

### 阶段 C · 项 5（pivot）
`Parse` 加 pivot 参数 → `MeshLoader` 应用 → 读字段 → probe 验证 pivot=[0,1,0] 时缩放绕 Y=1 对称。

### 阶段 D · 项 3 + 4（generateMaterial + 纯色贴图）
`STexture::CreateFromColor` → `TextureCache` → `SMaterial::MakeDefault()` → `GenerateMaterialFromModel()` → 三级优先级。
验证：table 用 `"generateMaterial": true` → 变成**绿色**（`Kd(0.006,0.80,0.025)`）而不是 mat1 的贴图色。


> user:static STexture* MakeFromColor(unsigned int width, unsigned int height, unsigned int channels,glm::vec3 color);

### 阶段 E · 项 2（模型资产 + entity 层级）
`SModel` → `MeshLoader` 输出 node 树 → `InstantiateModel` → Editor 里实例化。
验证：`"merge": false` → Hierarchy 面板出现 `Table → 子节点` 树 → 桌子分成 2 个 draw call，绿色部分和灰白部分各按自己的材质渲染 → 拖动根节点整个桌子跟着动。

### 阶段 F · 收尾
`SProjSetting::LoadAssets` 日志加上：资产类型 / group 数 / 材质来源（generateMaterial 还是 material 字段），便于排查。

---

## 8. 验收清单

| # | 检查项 | 通过标准 |
|---|---|---|
| 1 | probe 顶点数 | `table.glb` 450 / `table.obj` 1524 / `teapot.obj` 18960 **不变** |
| 2 | probe bbox | `table.glb` scale=1 → `X[-1,1] Y[-0.2056,1.7038] Z[-1,1]` **不变** |
| 3 | 缺失文件 | `__nope__.glb` → NULL + stderr 有错误，**不崩** |
| 4 | 硬边 | `table.glb` 渲染出台面的**棱角**（不是圆角）← 阶段 A 关键验收 |
| 5 | **嵌套渲染** | Scene → 父 → 子(带 SRenderRes)，**子能渲染** ← 阶段 B 关键验收 |
| 6 | **嵌套 Program** | 子 entity 上的 YSpin **会转** ← 阶段 B 关键验收 |
| 7 | `merge:true` | Model 实例化出 1 个 entity，材质 = `material` 字段指定的 |
| 8 | `merge:false` | Model 实例化出 **entity 树**，Hierarchy 面板能看到层级 |
| 9 | `merge:false` 材质 | 桌子的**绿色部分和灰白部分分别按各自材质渲染**（2 个 draw call） |
| 10 | 层级变换 | 拖根节点 → 整个桌子动；单独拖子节点 → 只动那一部分 |
| 11 | `generateMaterial:true` | 桌子用模型自带材质（绿），`material` 字段被忽略 |
| 12 | `material` 单独用 | 桌子用 mat1 的贴图（当前行为） |
| 13 | 优先级 | 同时写 `generateMaterial:true` 和 `material` → **generateMaterial 赢** |
| 14 | `scaleFactor` | teapot 0.1 / table 1，尺寸符合预期 |
| 15 | `pivot` | pivot=[0,1,0] 时缩放绕 Y=1 对称；默认 [0,0,0] 行为不变 |
| 16 | 未知字段 | 写一个不认识的 key → 有 warning，不是静默忽略 |
| 17 | 回归 | Editor / Sandbox 标题正确、stderr 空、ExitCode 0 **且 stdout 有每帧输出**（见下方"验证陷阱"） |
| 18 | 内存 | 反复 `LoadAssets()` 10 次，贴图/网格数量不涨 |
| 19 | **坐标系** | `table.obj` 解析出 `Y[-1.704, 0.206]`（高度在 Y）✅；`table.glb` 需重新导出或改用 obj（见 2.7） |

### ⚠️ 验证陷阱：`OnInit` 返回 false 时，进程退出码仍然是 0

`Core/EntryPoint.h:29`：

```cpp
if (app->OnInit()) {                 // ★ 返回 false -> 主循环整个被跳过
    while (!app->ShouldClose()) { ... }
}
app->OnShutdown();
```

→ `OnInit()` 返回 false 时，**主循环一次都不跑**，但进程照常走完流程、**ExitCode = 0**、
窗口标题也是对的、stderr 也是空的。

**所以"退出码 0 + 标题对 + stderr 空"≠"跑起来了"。**
2026-11-07 就被这个骗过一次：Editor 报"实跑通过"，实际一帧都没渲染。

**判定方法**：看 stdout 有没有每帧输出
- Editor → 有 `FPS: xx` 行
- Sandbox → 有大量 deltatime 行（每帧一行）

`E:\Six\_debug_artifacts\run_apps_topmost.py` 已经加了这个判定（输出 `>> 主循环: RAN / *** NOT RUN ***`）。

⚠️ 推论：**一个资产加载失败不应该让整个 Editor 起不来**。`SEditorApp.cpp` 里那种
`ok &= false` 的写法，在资产系统还没覆盖到某个类型时（比如 `"asset-type": "Model"` 还没实现）
会让 Editor 静默地什么都不渲染。**建议改成只打日志、继续跑**。

---

## 9. 风险与已知缺口

| 风险 | 说明 | 缓解 |
|---|---|---|
| **`FilterRecursive` 性能** | 每帧对整棵场景树递归收集 | 场景树小，可接受；大树再优化（缓存可见性） |
| **变换分解丢失负缩放** | `length()` 不带符号 → 镜像模型会翻转 | `DecomposeTransform` 里单独判符号（见 2.4） |
| **glTF 内嵌贴图** | assimp 解到临时路径，不可控 | 第一版只支持纯色；贴图走 `material` 外部资产 |
| **1×1 贴图缓存释放时机** | 晚于 GL context 销毁 → `glDeleteTextures` 崩 | `SAssetsManager::Clear()` 里一并清（`~SApplication` 顺序已正确 ✅） |
| **`m_data` 释放方式不统一** | stbi 用 malloc、我们要用 new[] | 统一改成 `new[]` 拷贝，析构统一 `delete[]` |
| **pivot 与落地混淆** | pivot 不解决陷地 | 文档明确；落地用 entity transform |
| **`SMaterial` 标量成员无效** | `metallicFactor` 等 shader 不读 | 已在 4.1 记录；generateMaterial 走贴图 |
| ~~Hierarchy 面板只显示一层~~ | 已确认 `DrawEntityTree` 递归 ✅ | 无风险，不用改 |
| **`SModel` 引入新的资产类型** | Manager 需注册 creator | `SProjSetting::LoadAssets` 里加一行 `RegisterCreator(Model, ...)` |

---

## 10. 需要你拍板的遗留点

1. ~~**`asset-type` 用 `"Model"` 还是让 `"Mesh"` 也支持 merge**~~ → ✅ **已定：新增 `"Model"`**（2026-11-07）

2. ~~**`merge:false` 的分组粒度**~~ → ✅ **已定：按 node 树分**。`SNode` 直接拥有它的 `subMeshes`，node 层级与几何层级都是显式的；一个 node 挂多块几何时各自拆成子 entity（`SRenderRes` 同类型只能有一个）。

3. **⏳ 待你拍板：`generateMaterial` 生成的 shader 用哪个**
   - 方案 A（**推荐**）：引擎默认 `#Shader/DefaultShader.vert/.frag` —— 和 mat1 一致，材质资产之间的视觉统一
   - 方案 B：材质资产里指定的 shader —— 但那样 `generateMaterial` 就没有独立意义了（材质和 shader 都指定了）
   - → 我**先按方案 A 实现**，你一句话就能改。

4. **纯色贴图要不要 sRGB 内部格式**（`GL_SRGB8_ALPHA8`）：
   - 现状 `GL_RGBA` → 显示值正确但物理不正确
   - 改的话**所有现有贴图都要一起改**，否则颜色全变
   - → 建议**本次不动**，只在文档记一笔
