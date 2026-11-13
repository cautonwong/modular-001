# 组件化 monorepo 的隔离和发布规则

状态：2026-11-11。适用于 IDIS 以及后续产品线。目标是让一个产品线的改动不改另一个产品线的行为。

## 1. 边界

| 层/目录 | 所有者 | 允许的改动 |
|---|---|---|
| `components/*` | 组件 owner | 加法 API、bug、安全；旧语义不变 |
| `domain/*` | domain owner | 加法 API、新模块、新值对象；旧结构布局不变 |
| `application/*` | 产品/应用 owner | 产品用例；不写硬件 |
| `infra/*` | 平台 owner | 驱动、存储、OS 适配 |
| `targets/<product>` | 产品 owner | 组合根、类处理器、板级适配 |
| `products/*` | 产品 owner | 产品 BOM、版本、功能开关 |

硬规则：

1. 产品 target 不 include 另一个产品 target。
2. `components/`、`domain/`、`application/` 不 include `infra/` 或 `targets/`。
3. OBIS 数值只在 `targets/idis_ip_meter/mapper_idis/`。
4. 共享结构体的字段只增不减；旧字段语义和默认值不变。
5. 持久化格式带版本；旧版本必须能读或明确迁移。

## 2. 版本

- 每个 `component.yaml` 带 semver。
- 产品 `product.yaml` 固定依赖版本，形成 BOM。
- 共享组件加法改动升 minor；行为变化升 major。
- 契约头文件带 `version` 或变更日志。
- 产品发布只升自己的 BOM，不强制其他产品跟版本。

## 3. 协作

- 每个组件有 owner，跨组件改动需要 owner 评审。
- 产品 target 的改动默认只影响本产品。
- 共享组件改动必须附所有消费者的回归结果。
- 新增产品线用新 target 和 product，不修改现有产品 recipe。

## 4. 发布

- 组件独立打版本，产品独立打版本。
- 发布门禁：本产品测试、共享组件契约测试、层规则。
- 一个产品线的发布不阻塞另一个，除非共享组件 major 升级。
- 回滚以产品 BOM 为单位，不靠回滚整个 monorepo。

## 5. 现有检查

- `tools/check_components.py`：manifest 和层依赖。
- `tools/check-layers.sh`：include 方向。
- `tools/check_domain_contracts.py`：domain 不泄漏 COSEM/target。
- 每个产品独立 `tests/` 目标。

## 6. IDIS 当前改动是否合规

| 改动 | 隔离方式 |
|---|---|
| `nd_axdr` tag 辅助 | 只加函数，旧 raw 读写不变 |
| Clock/Register A-XDR tag | 只改 `targets/idis_ip_meter` 类 |
| `domain/*` 新契约 | 只加头文件和类型，不改旧结构 |
| `nd_idis_profile/profiles/event` | 只在 IDIS target 和测试 |
| `infra/memory/file_store` | 新增 infra 模块，旧 store 不变 |
| host runner | 新增 `idis_host_runner`，不改 698 `host_runner` |

## 7. 待补

1. 把 `component.yaml` 和 `product.yaml` 的版本检查接进 CI。
2. 生成产品 BOM 和依赖图。
3. 为共享组件加消费者回归矩阵。
4. 把 `git diff` 路径检查接入 PR：IDIS 改动不能碰 698 target。
