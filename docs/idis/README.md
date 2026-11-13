# IDIS Pack 3 文档转换

来源是父目录 `/home/edge` 下的四份 PDF。

| 源文件 | 页数 | 内容 |
|---|---|---|
| `IDIS-S03-001 - object model Pack3 Ed1.0 - V3.pdf` | 61 | IDIS P3-OBJ Ed.1.0，Excel 导出的对象模型 |
| `IDIS-S03-001 Pack3 IP profile-X ed1.0 Hexing Electrical.pdf` | 149 | IDIS P3-IP-PROF-X Ed.1.0，IP 通信配置、用例、安全 |
| `Blue-Book-Ed14-V1.0.pdf` | 623 | DLMS UA 1000-1 Ed.14，COSEM 接口类和 OBIS |
| `Green-Book-Ed-10-V1.0.pdf` | 553 | DLMS UA 1000-2 Ed.10，架构、协议、安全、传输 |

IDIS 文档引用的是 Blue Book Ed 12.2 和 Green Book Ed 8.2。手里的版本更新，规划里按可用版本读，遇到行为差异以 IDIS 要求为准。

两份 IDIS 文档和两份 DLMS UA 文档都受版权约束，仅作为内部开发依据，不要对外分发。

## 架构约定

- `components/protocol/dlms/` 只定义 A-XDR、APDU、关联、安全、链路和 `nd_cosem_port_t`，不定义 COSEM 类、类注册表或对象表。
- 所有 COSEM 类和 OBIS 数值都在 `targets/idis_ip_meter/`。`mapper_idis/nd_idis_ids.h` 是唯一允许写 OBIS 数值的代码目录。
- port 实现按 `switch (class_id)` 调用类处理器；类处理器按 OBIS 调用 domain、端口或 infra（仅 target）。没有对象查找表。

## 生成物

| 文件 | 说明 |
|---|---|
| `IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt` | `pdftotext -layout` 原始文本，保留页面分页符 `\f` |
| `IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt` | 同上 |
| `Blue-Book-Ed14.txt` | Blue Book 原始文本 |
| `Green-Book-Ed10.txt` | Green Book 原始文本 |
| `object_model.csv` | 对象模型主表解析结果，356 个对象、1893 条属性/方法行 |
| `object_model_by_class.md` | 按 IC 分组的对象与属性清单，便于 grep |
| `ip_profile_basic_objects.csv` | IP profile 表 7 的 171 个 BASIC 对象 |
| `ip_profile_basic_objects.md` | 同上，按 IC 分组的可读版本 |
| `ip_profile_comm_objects.csv` | IP profile 表 8 到 11 的 PUSH 和通信对象 |
| `all_obis_raw.csv` | 两份 IDIS 文本里所有 OBIS token，带页码和上下文 |
| `all_obis.csv` | 合并后的 362 个唯一具体 OBIS，含 IC、名称、来源、状态 |
| `obis_inventory.md` | 同上，完整清单 |
| `obis_patterns.csv` | 24 个通配 OBIS 模式，例如 `1-0:x.32.0.255` |
| `obis_members.csv` | 1979 条属性/方法行，带 domain、生命周期、层次、阶段 |
| `obis_members.md` | 同上，按 OBIS 分组 |
| `obis_by_domain.md` | 按 domain 分组的 OBIS 归属 |
| `obis_logic_chains.csv` | 1979 行逐成员数据结构、GET/SET/ACTION 链路、现有代码锚点和缺口 |
| `obis_logic_chains_objects.md` | 362 个 OBIS 的对象级逻辑链索引，按 domain 分组 |
| `obis_logic_chains.md` | 类级、domain 级和跨 domain 的逻辑链分析 |
| `domain_extension_points.md` | 每个 domain 的现有契约、扩展点、建议接口和开闭原则分类 |
| `architecture-baseline.md` | 概要设计：组件、port、运行模型、状态、持久化、测试 |
| `domain-preparation.md` | domain 缺口量化、语义契约、准备顺序 |
| `domain-state-models.md` | Activity Calendar、需量历史、拉闸、时钟、事件日志状态模型 |
| `domain_coverage.csv` | 按 domain 聚合的成员、对象、support 和缺口 |
| `domain_coverage.md` | 同上，可读版本 |
| `domain_member_coverage.csv` | 1979 条成员逐行 owner 和契约 |
| `domain_member_coverage.md` | 成员级覆盖汇总 |
| `domain_logic_chains.md` | 12 条跨 domain 逻辑链和代码嵌入 |
| `obis_domain_embedding.csv` | 362 个 OBIS 的对象级数据结构、domain 组件、代码锚点和缺口 |
| `obis_domain_embedding.md` | 同上，汇总 |
| `chain_templates.csv` | 74 个链路模板的成员、domain 组件、数据结构和缺口 |
| `chain_templates.md` | 同上，索引 |
| `axdr-contract.md` | A-XDR 类型标签、长度和最小向量 |
| `preparation-tracker.md` | Q1 到 Q9、契约、spike、工程准备的跟踪表 |
| `security-profile.md` | 安全上下文、密钥所有权、帧计数器、crypto 边界 |
| `monorepo-isolation.md` | 组件边界、版本、发布和跨产品隔离规则 |
| `domain-enum-audit.md` | domain enum 的归属和清理规则 |
| `event_descriptor_map.csv` | 180 个 IDIS event code 的 kind/source/severity |
| `decisions.md` | 设计决策记录和待确认问题 |
| `interface-freeze.md` | 接口冻结规则、当前状态和顺序 |
| `resource-budget.md` | 结构体大小、RAM/flash 和持久化预算 |
| `state-ownership.md` | domain/target/persistence 状态所有权和掉电恢复 |
| `design-readiness.md` | 开工前准备清单、风险切片和阻塞项 |
| `profile-store-design.md` | Profile store 记录格式、环形状态、CRC 和测试 |
| `demand-snapshot-design.md` | 需量 snapshot/reset/next_period 和 IC5 映射 |
| `dlms-assoc-design.md` | 关联状态机、HLS 验证点、帧计数器和重放 |
| `alarm-state-design.md` | 事件码到告警位、filter、clear 的原型 |
| `measurement-design.md` | 瞬时量数据形状、legacy 换算、104/105 OBIS 映射 |
| `script_tables.csv` | 67 条脚本动作，含脚本表、script id、service、目标对象和参数 |
| `script_tables.md` | 同上，按脚本表分组 |
| `script_target_check.md` | 67 条脚本动作的目标检查，当前 0 problems |
| `bluebook_class_check.md` | IDIS 成员矩阵与 Blue Book 类定义的逐版本差异 |
| `object_member_gaps.md` | 每个 OBIS 实例相对 Blue Book 的属性缺口，当前为 0 |
| `profile_capture_objects.md` | 22 个 Profile Generic 的捕获对象、周期和容量 |
| `target_matrix.md` | 六个 target 的硬件、协议栈、M-Bus 选项和缺口 |
| `mbus_standards_checklist.md` | M-Bus 需要但仓库缺失的 EN 13757/60870-5 章节 |
| `event_codes.csv` | IP profile 第 10 节打印的 180 个事件码 |
| `alarm_bits.csv` | Alarm Register 1/2 的 52 个位映射 |
| `obis_coverage.md` | 覆盖报告，列出冲突、非法字段、拼写错误、仅 IP profile 对象 |
| `idis-pack3-plan.md` | 开发规划 |
| `roadmap-next.md` | 当前实现与阶段 0 到 9 的对照、P0/P1/P2 路线图和退出条件 |
| `roadmap-decisions.tsv` | 2026-11-13 roadmap 运行的决策记录 |
| `profile-wear.md` | profile flash 写入放大和擦写寿命测量 |
| `object-spot-check.md` | 20 个对象模型行与原始文本抽查 |

## 重新生成

```bash
cd /home/edge
pdftotext -layout "IDIS-S03-001 - object model Pack3 Ed1.0 - V3.pdf" \
  modular-001/docs/idis/IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt
pdftotext -layout "IDIS-S03-001 Pack3 IP profile-X ed1.0 Hexing Electrical.pdf" \
  modular-001/docs/idis/IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt
pdftotext -layout Blue-Book-Ed14-V1.0.pdf modular-001/docs/idis/Blue-Book-Ed14.txt
pdftotext -layout Green-Book-Ed-10-V1.0.pdf modular-001/docs/idis/Green-Book-Ed10.txt

cd modular-001
python3 tools/parse_idis_om.py \
  docs/idis/IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt \
  docs/idis/object_model.csv
python3 tools/extract_idis_obis.py \
  docs/idis/IDIS-S03-001-objectmodelPack3Ed1.0-V3.txt \
  docs/idis/IDIS-S03-001Pack3IPprofile-Xed1.0HexingElectrical.txt \
  docs/idis/all_obis_raw.csv
python3 tools/build_obis_inventory.py
python3 tools/build_obis_members.py
python3 tools/build_obis_logic_chains.py
python3 tools/build_script_tables.py
python3 tools/gen_idis_alarm_map.py
python3 tools/validate_bluebook.py
python3 tools/extract_event_data.py
python3 tools/validate_objects.py
python3 tools/validate_scripts.py
```

`tools/build_obis_inventory.py` 最后会做集合校验。raw 文本里的每个具体 OBIS 都必须出现在 `all_obis.csv`，否则脚本退出 1。

`tools/parse_idis_om.py` 依赖 `pdftotext -layout` 的列位置。每页表头列宽不同，脚本按页读取表头定位列。主表在第 8 到 43 页；第 44 页以后是事件日志和扩展表，脚本不解析这些表。

## 验证

```bash
./tools/check-idis-prep.sh
```

脚本会配置 host 构建、跑全部 ctest、运行 OBIS/method/script audit、检查组件清单和层规则，然后构建 104 固件并运行 `tools/check_idis_firmware.py`。

## 已知解析缺口

1. 少数跨页换行的对象行会漏掉。`all_obis.csv` 用全文 token 做集合校验，能保证 OBIS 不漏；`object_model.csv` 是结构化对象模型，用于生成 `nd_idis_ids.h` 和成员矩阵，两者互补。
2. `ip_profile_basic_objects.csv` 的 171 行中，第 86 到 105 行和第 168 行在 PDF 里换行，已按页面内容手工补齐。
3. PDF 表格里的 `0x08`、`0x10` 等列是表的类型标签或默认值，不是 DLMS A-XDR tag。属性类型以 `Attribute Type` 列为准。
4. 扩展 D 和 M 的对象已按页内顺序配对。事件日志表（第 44 到 53 页）还没有结构化解析，需要时按页查原始文本。
5. `all_obis.csv` 的冲突和非法字段是文档缺陷，不是解析错误。开发前需要和 Hexing/IDIS 确认，见 `obis_coverage.md`。
6. `script_tables.csv` 覆盖 67 条脚本动作。MDI reset 脚本 1 和镜像激活脚本 1 的动作列表在文档里没有打印，只给了触发关系；费率脚本表的 `*` 和 `[1..2]` 是范围占位。MDI 脚本按 Blue Book 4.3.6 的工作假设是 ACTION class 7 method 2 `capture`，待确认。
7. `bluebook_class_check.md` 用 Blue Book Ed14 对照成员矩阵。Profile Generic 的 `capture` 方法和 v0 buffer 方法已补进矩阵；IC 6、8、11、122 的 Blue Book 可选方法 IDIS 没有使用，首期不实现。
8. `profile_capture_objects.md` 是 22 个 Profile 的人工整理表。对象模型里只有 OBIS 的简写捕获项需要按所在类的默认属性补全，Communication Details Log 和 M-Bus Control log 的结构要按 IP profile 6.12 和扩展 M 处理。
