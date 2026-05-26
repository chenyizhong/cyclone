# Cyclone demo 版本管控文档

## APP版本命名规则
- 版本号格式: 主版本号.次版本号
- 示例: S1.00
## 核心组件版本命名规则
- 版本号格式: C主版本号.次版本号.修订号
- 示例: C1.0.0
## ESP-IDF版本命名规则
- 版本号格式：v主版本号.次版本号.修订号
- 示例：v5.5.1 stable

## 版本更新记录

| APP版本号 | Core版本号 | IDF版本号 | 更新时间 | 更新类型 | 更新内容 | 负责人 |
|-----------|------------|-----------|-----------|-----------|---------|---------|
| S1.00 | [core.gui C1.0.0]((https://bitbucket.org/johnsonhealthtech/core.gui/commits/branch/Support_P4))| v5.5.1 stable | 2025-12-19 | ✨ 新功能：新增功能或特性| 初始版本 | Wushengwen、StoneTang、Hanzheng、Antony、夏慧 |



## 更新类型说明
- ✨ 新功能：新增功能或特性
- 🔨 改进：性能优化或功能改进
- 🐛 修复：Bug修复
- ⚠️ 废弃：即将移除的功能
- 🗑️ 移除：删除的功能或特性

## 版本号说明
- S: 代表是Console APP
<span style="color: gray;">主版本号: 重大架构变更或已定版版本基础上升级</span>
<span style="color: gray;">次版本号: 每一次的送测版本升级</span>

- F: 代表是Fonsole APP
<span style="color: gray;">主版本号: 重大架构变更或已定版版本基础上升级</span>
<span style="color: gray;">次版本号: 每一次的送测版本升级</span>

- C: 代表核心组件(Core Component)
<span style="color: gray;">主版本号: 重大架构变更或不兼容的API修改</span>
<span style="color: gray;">次版本号: 向下兼容的功能性新增</span>
<span style="color: gray;">修订号: 向下兼容的问题修复</span>