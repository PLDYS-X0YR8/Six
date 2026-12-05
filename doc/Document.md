# Six文档
本文档作为Six pre-alpha v0.0.4版本的说明文档。
       
## 目录

0. [项目介绍](../README.md)
1. [历史/里程碑](#1-历史)
2. [快速开始](#2-快速开始)
3. [核心架构](#3-核心架构)
4. [后续计划 (TODO)](#4-后续计划-todo)
       
---

## 1. 历史

以下是 SixEngine 主要的开发里程碑：
       
### v0.0.1：起点
*   **图形起步**：完成了 OpenGL 的基础封装（VAO/VBO/EBO），跑通了第一个带贴图和光照的立方体。
*   **编辑器雏形**：集成 Dear ImGui 与 DockSpace，实现了基础的布局系统。
*   **架构确立**：引入了实体组件系统（`SEntity` / `SComponent` / `SSystem` / `SProgram`）。
*   **资产系统落地**：实现 `SAssetsManager`，支持通过 `.sixasset.json` 数据驱动加载 Assimp 解析的 3D 模型（GLTF/OBJ）。
### v0.0.2：引擎架构初步成型 
*   **多视口与输入隔离**：实现 `SViewport`（FBO），支持编辑器 UI 与 Game View 画面的彻底分离；重写了输入系统，实现了 Editor 与 Runtime 环境的焦点隔离。
*   **物理系统初步接入**：封装 `SPhysicsAPI` 接入 Bullet Physics。创造性地使用**增量回写**机制，解决了物理引擎与上层逻辑抢夺 Transform 修改权的问题。
### v0.0.3：引擎进一步发展 
- **物理系统进一步接入**：加入对不同碰撞体的支持，加入 `SCollider` 系列组件，加入对触发器的支持。

- **加载场景树**：实例化场景文件，以加强引擎的灵活性。
  
- **新增常用工具库**：增加常用工具RandomAt与BeepSound

### v0.0.4：加入音频(当前版本)

- **新增音频系统**：加入**音频系统**，实现对音频的控制与播放、加载等
- **优化编辑器**：加强`Hierarchy`与`Inspector`的能力，支持物体操作，添加组件、脚本、系统等

------

注:以下0.0.x为小版本,更新内容小

##### v0.0.5：中文资产支持

##### v0.0.6(TODO)：PhysicsSystem增加gravity调节,playercontroller滚轮调速

