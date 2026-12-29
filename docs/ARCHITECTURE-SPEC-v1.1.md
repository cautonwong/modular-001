# modular-001 架构规范 v1.1

> 版本：v1.1（2026-12-28，基线 `a13f39d3`）
> 定位：100 条产品线的底座。产品线拿到就能二开，同域新产品 3 天交付，永远单主干不乱，
> 实时性/通用性/安全性有证据。
> 适用范围：一切非 Linux 式嵌入式产品（工业级、消费级）。Linux 级整机（路由器/BMC/IPC 网关）
> 不在覆盖目标内，只借治理。
> 本规范的证据底账见仓库 Issue `#18`《全量审计 · 全嵌入式调查 · 平台蓝图》；
> 条款来源为 Issue `#19`《`modular-001` 架构规范 v1.0》全部 14 章，并落入 2026-12-28
> 逐章审查的 **7 项修订**（预算棘轮、`product.toml` v2、完成通知静态化、C11 异步硬约束、
> 中间件资源档豁免、EU CRA/分支纪律分层、RTOS 路径修正）。
> 条款用语：**必须/禁止** = 门禁强制或按文末绑定表进入 `PLANNED-M0..M3`；**应** = 偏离须登记理由；
> **可** = 允许。每条带 `Cxx` 编号的必须/禁止条款均在文末《规范条款—门禁绑定表》逐条绑定，
> 禁止悬空宣称。

---

## 1. 总原则

1. **纯领域内核 + 协议对象表工程 + 静态组合根 + 无驱动模型短调用链。** 这是本平台的架构叙事，
   不以 DDD 为卖点标签；DDD 是组织语言，战术层（聚合/值对象/不变量）必须真实，战略层靠
   上下文图约束（§4）。**【C01】**
2. **三不抽象**：无驱动模型、无 RTOS 抽象、无 HAL 抽象层。不想一层一层增加抽象层。复用靠
   消费者端口，不靠模型；适配付在组合根，不付在全平台。**【C02】**
3. **三性**：实时性、通用性、安全性都要，且都要有证据（测量/门禁/HIL），不接受只有文档宣称。
   **【C03】**
4. **单主干**：永远只有一个主干。差异靠配置表达，不靠分支（§11）。**【C04】**
5. **预算可证明（v1.1 修订）**：ROM/RAM/栈/时延/磨损都有账，账进 `product.toml`。每产品在
   `product.toml` 声明 ROM/RAM 上限，任何增量超账**阻断合并**；每产品预算执行**只降不升棘轮**，
   调整预算必须同时记录等量削减或例外评审。**【C05】【C06】**存量国网单相表（DL/T 645 +
   DL/T 698 双协议）与 IDIS 单相表执行 `< 100 KiB`（`< 102,400 B`）特例硬红线，按 Demolition
   路线削减重复遗留 `app/` 达成，不以调大预算换通过；将来其他产品线按各自 `product.toml`
   独立定账，无此 100 KiB 限制。
6. **加目录，不加层**：发现、复用、验收的问题搬到构建期（名录、生成、契约测试），**禁止**
   为它们新增运行期中间层。**【C07】**

## 2. 四平面与依赖

```text
domains/      纯领域：聚合、值对象、不变量。不知道协议、不知道硬件。
components/   协议 / profile / 服务 / 存储 / 安全 / ipc / ai / mod_abi
infra/        soc（厂商原样）/ drivers（外设驱动）/ third_party（引入件原样）
targets/<线>/<产品>/   组合根：一块 PCB 一个 target，product.toml 声明闭包
```

1. 依赖**必须**单向无环并由门禁强制。**【C08】**`infra/` 与 `domains/`、`components/`
   **禁止**互相 include（即与 `domains/`/`components/` 完全正交）。**【C09】**
2. `domains/` **必须**纯：**禁止** include 协议头、厂商头、RTOS 头；**禁止**做 IO；
   时间、随机、存储**必须**经消费者端口注入。**【C10】**
3. 共享层**禁止**可变全局；状态**必须**放在定长不透明 storage 里，调用方分配（`.bss`），
   0 malloc、0 destroy 语义，内存账链接期闭合。**【C11】**
4. 生产代码**禁止** `malloc`/`strcpy`/`sprintf` 类不安全函数；关键尺寸**必须**用
   `_Static_assert` 钉死。**【C12】**
5. 每个 target **必须**有 `product.toml`，它是声明的唯一事实源；求解与 `ΔROM` 反馈由工具完成。
   **【C13】**（v1.1 修订）`product.toml` 采用 **`schema_version = 2`**：`[realtime]`、
   `[[queues]]`、`[[storage_wear]]` 定义为按产品剖面/tier 生效的可选校验节，简单产品未声明
   对应剖面时不强制填写；**删除手抄 `order`**，依赖闭包与拓扑**必须**由求解器自动生成，
   不再维护手写顺序表。**【C14】**

## 3. 消费者端口（复用的唯一机制）

1. **消费者定义端口**：需要能力的一方定义极小端口（通常 ≤4 个方法），提供方在组合根实现
   并注入。端口只表达业务/线级动作，不表达硬件型号。**【C15】**
2. **按基数分流**：基数 = 1 时**必须**用链接期静态端口，零虚表、LTO 内联、调用图闭合；
   基数 ≥ 2 时**必须**用极小 Flash `const` 操作表 + `void *ctx`；跨分区/动态边界**必须**用
   版本化 POD ABI（`components/mod_abi`）。**【C16】**
3. 端口随业务能力增长，**禁止**随板子数量增长；新增端口**必须**登记：消费者、方法、时限等级、
   同步/异步形态。**【C17】**
4. **禁止**通用 device 模型、运行期驱动注册表、vtable 总线、运行期板型探测；checker **必须**
   拦截 `driver_ops_t`/`bus_ops_t` 类符号。**【C18】**
5. 例外（**必须**评审登记、最小范围）：第三方中间件边界、运行期硬件变体、异构子系统、
   安全隔离。**【C19】**

## 4. 领域建模

1. 聚合**必须**不透明、定长 storage、不变量可证（CBMC 优先）。值对象优先于裸整数/裸数组。
   **【C20】**
2. **必须**有一页上下文图：真实限界上下文（如国网协议上下文、IDIS 协议上下文）与领域
   （计量/费率/遥测）的映射写明；`common` **禁止**成为杂物桶，新增 common 内容**必须**评审
   并更新上下文图。**【C21】**
3. `profiles`（协议对象表）与 `domains` 的迁移判据：不变量密度高、与线格式无关的逻辑应迁入
   `domains`；纯线格式映射留在 `profiles`；**禁止**为凑领域占比而搬代码。**【C22】**
4. **禁止**引入事件总线/仓储框架类 DDD 仪式层。**【C23】**
5. 跨聚合编排**必须**在 `components/services/` 或组合根显式写明；文档宣称的机制（如分发层）
   要么实现要么标注未实现，**禁止**文档与代码不一致。**【C24】**

## 5. 三不抽象的落地

### 5.1 无驱动模型（V16 治理四件套）

驱动直接对消费者端口实现（§3）。调用链目标 2–3 跳。治理靠名录 + 兼容矩阵 + 契约测试 +
漂移报警，不靠模型；**禁止**新增通用 device 模型/驱动注册表/`device_ops`。**【C25】**

v1.1 补入的四件套治理：

1. **SoC 外设 LL 库上收 `infra/soc/<vendor>/<soc>/`**：两计量 target 同名 board 文件**禁止**
   静默漂移，漂移**必须**由契约基线报警；通用 UART/SPI/IIC LL 库**必须**上收共享，board
   只留产品差异。**【C26a】【C26b】**
2. **board 数据化与冲突静态校验**：`board/` 收缩为引脚/时钟/总线/DMA/存储几何数据表，
   构建期**必须**静态校验总线/DMA 通道冲突与引脚复用冲突。**【C26c】**
3. **驱动行为契约测试套件**：每个驱动**必须**通过 host 假总线回放 + init 失败/有界超时/
   BUSY/`start`/`step` 契约套件并进入驱动名录；名录**必须**达到 100% 契约测试覆盖。**【C27】**
4. **热路径调用跳数抽查**：关键端口与协议热路径**必须**满足 `<= 4` 跳抽查并进门禁。**【C28】**

### 5.2 无 RTOS 抽象

1. **禁止** `nd_rtos_*` 类通用适配层。（v1.1 修正）RTOS 内核原样置于
   `infra/third_party/<rtos>/`，或经**锁定版本的外部 manifest/workspace** 引入，严禁散落进
   共享层；配置、入口、glue 留在 target。**【C29】**
2. 一个产品选一个 RTOS、不切换；target **必须**直接 include 具体 RTOS 头、调用具体 API，
   显式依赖。**【C30】**
3. `domains/`、`components/` **禁止** include 具体 RTOS 头；定时/互斥/队列需求**必须**经
   target 回调或消费者端口供给。**【C31】**
4. 换 RTOS = 复制 target 改具体依赖，**禁止**写适配层。任务/队列/信号量**必须**静态分配，
   0 动态堆。**【C32】**

### 5.3 无 HAL 抽象

1. 厂商 HAL/SDK 原封不动放 `infra/soc/<厂商>/<芯片>`，保留厂商结构；**禁止**包通用 HAL、
   **禁止**做运行期 SoC 探测。**【C33】**
2. 新 SoC/新板移植在组合根做：选 soc/board/rtos（`product.toml`）→ 写 board（寄存器/厂商 API
   直用）→ 写薄适配绑定端口 → 缺实现**必须**编译期失败；host 测试**必须**链接假 board。
   **【C34】**
3. 共享层**禁止** include 厂商头；平台能力只经 target 实现的端口进入。**【C35】**

### 5.4 外设驱动写法

1. 板外器件（计量芯片、AD 芯片、EEPROM、SPI Flash、ESAM 等）驱动**必须**自己定义总线端口，
   只懂器件寄存器与时序，不懂引脚/SoC/RTOS。范例：`nd_eeprom_bus_t`、`nd_rn8209_bus_t`。
   **【C36】**
2. 驱动状态**必须**定长不透明 storage，可多实例；**禁止**全局单例。**【C37】**
3. 慢器件驱动**必须**提供 async 步进形态（`start`/`step`，一步至多一次总线事务，**禁止**内部
   轮询等待）；同步形态只是步进到完成的兼容包装。**【C38】**
4. 换 SoC 时驱动文件零改动，只重写 board 适配；驱动内**禁止** `#ifdef 某SoC`、**禁止**直调
   HAL/RTOS。**【C39】**
5. 驱动验收**必须**有：host 假总线单测（寄存器级回放）+ 契约测试 + 名录登记（器件/接口/
   时序参数/已验证 SoC 列表）。**【C40】**

## 6. 异步与队列（不是全部异步，是全部有界）

1. **三级分工**：硬实时直通同步（采样时刻、电流环/PID、PWM、保护，排队即事故，同步直通 +
   硬件触发）；软实时队列（协议、UI、传感器，有界队列 + 时限）；后台队列（存储、日志、OTA、
   扫描、TLS 握手，低优先级 worker/步进，永不阻塞上两层）。**【C41】**
2. 队列**必须**定长有界、静态分配、0 malloc；深度与满策略进 `product.toml`。条目**必须**为
   POD 描述符，数据本体在调用方静态缓冲/RAM 影子，**禁止**队列拷贝大块数据。**【C42】**
3. **满策略逐队列写死五选一**：合并（同键只留最新）/丢新+计数/丢旧/带超时堵/满=故障。
   合并优先于排队。丢弃**必须**计数进门禁，**禁止**静默丢。**【C43】**
4. 按时限域分队，不按服务分队。执行宿主双形态、同一代码：裸机主循环在步进预算内推进；
   RTOS 低优先级 worker 推进；组合根决定宿主。**【C44】**
5. 步进预算与 handler `max_time` **必须**实测进门禁；队列水位、丢弃计数、handler 耗时**必须**
   可见（发布门）。看门狗喂**进度证据**，**禁止**无条件踢狗。**【C45】**
6. **完成通知（v1.1 修订）**：默认**必须**采用静态 `done_event_id` / 事件位 / 状态轮询并在
   组合根静态分发，严守 `unresolved_indirect_calls` 零增长；**禁止**把任意函数指针回调作为
   默认完成通知。仅在登记例外处允许受控回调，且回调内**禁止**同步慢活（防递归卡顿）。
   **【C46】**
   - **事件五分类（必须落地）**：① 最新值合并（永不排队，影子 + dirty flag）；② 边沿事件
     （饱和计数）；③ 样本流（有界环 + 背压）；④ 命令队列（带 margin）；⑤ 完成事件
     （带 `generation` 代次号）。**【C47】**
   - **异步完成代次**：异步操作与完成事件**必须**携带 `generation` 代次号，以拦截取消/超时
     后的迟到完成；代次不匹配的完成**禁止**提交状态。**【C48】**
7. **检查器禁区与主循环边界（v1.1 补强）**：
   - 驱动步进内同步 `delay` 轮询等待、无界忙等超时**禁止**（初始化与掉电紧急路径的同步等待
     除外，且掉电路径**必须**有能量账，见 §7）。**【C49】**
   - 主环内同步存储/网络、delay 轮询等待、忙等超时**禁止**。**【C50】**
   - **`step` 状态机是唯一内核**，同步接口只能是带时间截止期的薄壳，**禁止**并存两套状态机。
     **【C51】**
   - **A 档预算准入主循环**：主循环 handler 声明表（`Hz`、`deadline`、`declared_max_us`、
     `priority`、`overbudget_policy`）**必须**实现准入双账：仅当
     `declared_max_us + guard <= remaining` 才启动；`measured_max_us > declared_max_us` 触发
     **衰减实测最大值报警**；逾期按**动态优先级老化**；记 `overrun` 与 `slip` 双计数；
     利用率 `<= 70%` 为审查线。**【C52a】**
   - **可见性标配**：一条诊断命令**必须**能全量 dump 每队列
     `depth/current/high_watermark/rx/dropped/coalesced` 与每 handler
     `invocations/max_us/total_us/overrun/slip`。**【C52b】**
8. **不引入异步框架层**：队列与步进状态机就是全部机制；**禁止**新增运行期异步框架层。
   **【C52】**

## 7. 存储（慢器件不卡主循环）

1. 存储分级 S0–S4（关键参数/冻结数据/日志/大文件/镜像）；存储永远后台级。**【C53】**
2. 慢是物理，卡是选择：擦除（40–400 ms）是主犯，页写（3–5 ms）与低速总线是共犯。等待
   **必须**拿出主循环：异步提交队列（§6）+ 驱动步进 + DMA/中断完成。**【C54】**
3. **擦除不在写路径**：追加写 + 预擦扇区池 + 后台回收；双槽/双扇区 + CRC + 代际**必须**保证
   掉电原子性。**【C55】**
4. RAM 影子延迟合并提交；同记录待写**必须**合并只写最新。**【C56】**
5. **掉电路径必须有能量账（v1.1 补强）**：最坏写时间 `<=` hold-up 时间的一半，编译期断言 +
   HIL 实测双闭环；账没闭环**禁止**发布。国网 `PowerOff_Save_data` 42–70 ms vs
   `BOARD_HOLDUP_MS=20 ms` 列为 M0 优先闭环项。**【C57】**
6. 磨损寿命账进 `product.toml`（写频次 × 寿命 × 扇区数），超账红灯。**【C58】**
7. sim **必须**注入器件时序模型（页写/擦除/总线速率）；存储抖动直方图进发布门。**【C59】**
8. 消费者存储端口**必须**异步（submit/step）；同步端口只允许 §6.7 的例外路径。**【C60】**

## 8. 实时性

1. **采样面/计算面分离**：采样时刻硬件决定（PWM 中点触发 ADC 等），DMA 乒乓，ISR 只交接块
   描述符；计算消费块，按预算分级，截止期计数。**【C61】**
2. 块是实时货币：块长是时延/开销旋钮，**必须**写进 `product.toml`。快慢通道**必须**分离
   （保护快通道、计量慢通道）。**【C62】**
3. 实时分级与优先级表**必须**进 `product.toml`；临界区有预算且**必须**实测（最长关中断
   时间）；**禁止**无分析的优先级反转。**【C63】**
4. 过载**必须**有显式丢弃策略与 deadline-miss 计数进状态门禁，**禁止**静默降级。**【C64】**
5. WCET/时延证据分级：DWT 实测为底线，形式化 WCET 按认证需要。`wcet_us` 类声明**必须**有
   测量支撑，**禁止**只声明不测量。**【C65】**
6. 强实时直连例外通道（绕分发）**必须**登记：路径、预算、测量方式。例外是规范化的，不是后门。
   **【C66】**
7. 采样率每升一档，计算**必须**前移一层（ASIC/FPGA 抽取 → 双核分工 → CPU 收缩减块）；双核
   AMP **必须**传块描述符，**禁止**传字节流。**【C67】**

## 9. 通用性与领域扩张

1. 覆盖目标：非 Linux 嵌入式全覆盖。当前真覆盖 MCU 单核与双核 AMP（消息级）；MPU/SE/超低
   功耗为参考/缺口级；DSP/FPGA 前端/模组黑盒未覆盖——扩张按此矩阵推进，**禁止**夸大。**【C68】**
2. 新成品标准动作：新 `domains/<域>` 聚合（不变量可证）+ 复用 components + 补 infra 驱动
   （对端口、无模型）+ 新 target 组合根 + 验收/host 孪生/证据。目录是候选不是承诺，每波深做
   3–5 个。**【C69】**
3. 通用中间件（v1.1 修订）：**密码原语、TLS 与标准复杂协议栈禁止自研**，**必须**经
   `infra/third_party/` 隔离区引入经审计宽松许可库（如 Mbed TLS / TF-PSA-Crypto）；
   Cortex-M0 极简资源档允许经 CBMC 完整证明的极简 `blobstore`/`boot_guard` 与
   `littlefs`/`MCUboot` 按 `product.toml` 并存选型；标准已定义线格式的自研**必须**能跑
   一致性测试并有审计证据。**【C70】**
4. 引入件许可逐仓核：宽松许可（MIT/Apache/BSD）可引入并进 SBOM/SOUP；GPL 件只借机制或
   clean-room 重写。许可姿态未拍板前，此条按后果执行。**【C71】**
5. 第三方栈**必须**进隔离区：**禁止**漏类型进 `domains`，边界是消费者端口。**【C72】**
6. 无锚点硬件**禁止**宣称产品；host 孪生/工程 HIL/计量台/型式批准四级证据**必须**分开写。
   **【C73】**
7. 功能安全/法制计量/独立评估域（ASIL C/D、铁路 SIL、消防、支付、生物识别等）只做非安全
   分区/网关/工具/证据，**必须**有界宣称。**【C74】**

## 10. 安全性（分级阶梯）

1. `[safety] tier` **必须**进 `product.toml`，门禁随级升级：
   - L0 消费基线：无默认口令、常数时间比较、SBOM、签名更新、崩溃可观测；
   - L1 工业：+ IEC 62443、SDL、密钥/证书流程；
   - L2 法制计量：+ WELMEC 7.2 软件分离（计量域冻结、通信/UI 可更新）、身份绑定、干预证据；
   - L3 功能安全：+ IEC 61508/ISO 26262/IEC 62304/IEC 60730 对应等级、MC/DC、证书版本锁定。
   **【C75】**
2. **禁止**硬编码默认口令；口令/MAC/HLS 比较**必须**常数时间；**禁止**自研密码信封替代
   审计库。**【C76a】【C76b】**
3. **EU CRA（v1.1 修正）**：绑定至 `[safety] market` 与 `tier` 剖面；投放欧盟市场且具数字
   连接的产品**必须**激活 L0+CRA 全套（报告义务 2026-09-11、全面适用 2027-12-11：SBOM/CE/
   ≥5 年支持按期就绪）；其他市场按对应 `tier` 激活门禁，但**无默认口令、常量时间比较、
   签名启动/OTA 为全平台 L0 通用底线**。**【C77】**
4. 证据包随 CI 生成：安全手册 + 条款映射 + 追溯 + SOUP 归档；证据是产品的一部分，不是事后
   补的文档。**【C78】**

## 11. 单主干治理（100 条产品线）

1. 永远只有一个主干。**禁止**产品线分支、产品线主干、长期 release 分支。唯一例外：平台火车
   RC 稳定分支 `<= 2` 周且只收修复（LTS 同样只收修复）。**【C79】**
2. 差异阶梯（从轻到重）：订单 overlay → `product.toml` → board 目录 → 端口实现 → 新
   component。共享层**禁止** `#ifdef 客户X`，checker **必须**拦截并指路。**【C80】**
3. 未被 `product.toml` 选中的 component 不进镜像，零 ROM 成本。**【C81】**
4. 发布即 tag：`rel/<线>/<产品>/vX.Y.Z` **必须**打在主干 commit 上，各线独立打 tag；法制
   冻结冻 tag + 证据，不冻分支；hotfix **必须**先主干，再 cherry-pick 打补丁 tag。**【C82】**
5. 客户定制三档：overlay / 私有 target 仓（只含组合根、钉 tag）/ 插件 ABI。共享层改动
   **必须**先泛化进主干。**【C83】**
6. 分支纪律（v1.1 修正）：短命开发分支建议 `<= 2` 天、`> 3` 天自动提醒；一 PR 一意图；
   rebase 合并后删除。破坏性变更**必须**走 expand-contract 三步；改 API 者**必须**修全部
   消费者。大型结构重构**必须**采用 Branch-by-Abstraction 拆小提交渐进合入，**禁止**用
   机械 48 小时卡死替代小步拆分。**【C84】**
7. 合并队列**必须**测合并结果；依赖图**必须**选择受影响测试；**必须**有 `CODEOWNERS`
   分片审批与 tree-sheriff 回滚权。CI 分级：L0 秒级/L1 分钟级/L2 合并前/L3 夜间全量，
   HIL 只做发布门。**【C85】**
8. 痛的解法永远不是分支：CI 慢 → 受影响选择；认证冻结 → tag/证据；客户独占 → overlay
   三档；大重构 → Branch-by-Abstraction 小步合并；board 漂移 → 数据化 + 名录 + 漂移报警。
   **【C86】**

## 12. 二开与 3 天周期

1. 3 天口径：需求冻结、零件在手、开始写代码 → 3 天交付（镜像 + 验收证据，不含打样/认证）。
   **必须**诚实分档：同域新产品 1–3 天；邻域 3–7 天（驱动在库时 3 天）；新行业首产品 2–4 周，
   3 天只出孪生 demo 不承诺。**【C87】**
2. 二开五件套（地基，优先级序）：`nd check --affected` + 分级门禁 → 拆中心登记（目录发现，
   新行业/新产品零中心文件改动）→ 脚手架 `nd new target/domain/board/driver/protocol`
   （空壳孪生可跑）→ `product.toml` 求解 + `nd config explain` ΔROM/ΔRAM → 最小示例 +
   任务向文档。**【C88】**
3. 中心登记**禁止**硬编码白名单拒绝新行业；新模块/新产品**必须**靠目录发现。**【C89】**
4. KPI **必须**进门禁：脚手架生成 + 首构建每夜计时、首镜像墙钟、验收墙钟、每季度真实 3 天
   挑战、分支寿命 `> 3` 天报警。**【C90】**
5. 文档是任务手册不是规格库：每个任务（新 target/新驱动/新板）**必须**有可执行步骤；
   状态数字**必须**与代码一致，过期即缺陷。**【C91】**

## 13. 验证与门禁

1. 验证资产共享全产品线：单元测试、CBMC、TLA+、fuzz、验收矩阵、host 孪生。新增领域**必须**
   带不变量证明或说明为何不可证。**【C92】**
2. **必须**有 Proved / Not proved 声明：证了什么、没证什么，明写（见
   [docs/PROVED-NOT-PROVED.md](PROVED-NOT-PROVED.md)）。**【C93a】**
   覆盖率门禁**必须**有。**【C93b】**
3. 门禁分级（§11.7）；受影响选择是 100 线单主干的前提，不是优化项。**【C94】**
4. 验证资产**必须**分 `REFERENCE` 与 `LEGACY` 两档并共享（见
   [GOVERNANCE.md](../GOVERNANCE.md) §6）。**【C95】**
   HIL 是发布门：掉电保持、睡眠电流、时钟失效、ESAM 时序、计量校准、抖动直方图。HIL
   pending 的产品**禁止**宣称量产就绪。**【C96】**
5. 文档宣称与代码不一致是缺陷（§4.5）；计数类宣称（测试数、storage 处数）**必须**可脚本
   复现。**【C97】**

## 14. 例外与修订

1. 本规范的例外**必须**登记：条款、理由、范围、失效条件。例外不扩散成惯例。**【C98】**
2. 待定项（许可姿态、先做哪条产品线、人与硬件）由项目负责人拍板；拍板前本规范只记录后果，
   不预设结论。**【C99】**
3. 本规范随架构演进修订，修订**必须**走主干 PR，与代码同仓同审。**【C100】**

---

## 附录 A：《规范条款—门禁绑定表》

状态说明：`ENFORCED` = 仓库已有检查器且已接入 `tools/ci_matrix.py` / `ci.sh` / 必跑门禁；
`PLANNED-M0/M1/M2/M3` = 按 Issue `#18` 推进路线的目标里程碑与目标检查器路径，未落地前
不得把该条款宣传为已强制。路径均相对仓库根。

| 条款 | 内容摘要 | 状态 | 检查器 / 目标路径 |
| --- | --- | --- | --- |
| C01 | 纯领域内核 + 对象表 + 静态组合根，DDD 战术层真实 | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_domain_contracts.py`、`tools/checks/check_domain_definitions.py` |
| C02 | 三不抽象（无驱动模型/无 RTOS 抽象/无 HAL 抽象） | ENFORCED | `tools/checks/check_drivers.py`、`tools/checks/check_layers.py`、`tools/checks/check_platform_boundary.py`、`tools/checks/check_rtos_targets.py` |
| C03 | 实时/通用/安全三性必须有测量/门禁/HIL 证据 | ENFORCED | `tools/checks/check_evidence_stale.py`、`tools/generate_status_report.py --verify`、`tools/checks/check_acceptance_matrix.py` |
| C04 | 单主干，禁止产品线分支 | ENFORCED | `tools/checks/check_branch_policy.py` |
| C05 | 每产品 `product.toml` ROM/RAM 上限，超账阻断合并 | ENFORCED | `tools/check_elf_budgets.py`、`tools/product_manifest.py --check-all`、`tools/checks/check_idis_firmware.py` |
| C06 | 每产品预算只降不升棘轮（product.toml vs elf_budgets 基线） | ENFORCED | `tools/checks/check_product_toml_schema.py`、`tools/lib/config_solver.py`、`tools/check_elf_budgets.py` |
| C07 | 加目录不加层，禁止运行期中间层 | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_modules.py` |
| C08 | 四平面依赖单向无环 | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_units.py`、`tools/checks/check_build_visibility.py` |
| C09 | `infra/` 与 `domains/`、`components/` 互不 include | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_units.py` |
| C10 | `domains/` 纯，禁协议/厂商/RTOS 头与 IO | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_domain_contracts.py`、`tools/checks/check_platform_boundary.py` |
| C11 | 共享层 0 可变全局，静态不透明存储，0 malloc/0 destroy | ENFORCED | `tools/checks/check_mutable_globals.py`、`tools/checks/check_user_alloc.py`、`tools/checks/check_public_structs.py` |
| C12 | 生产代码禁不安全分配/字符串函数，尺寸 `_Static_assert` | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_conversion.py`、`tools/ci_matrix.py`（`host:strict` / `-Werror`） |
| C13 | `product.toml` 唯一事实源，求解器负责闭包与 `nd config explain` | ENFORCED | `tools/product_manifest.py`、`tools/lib/config_solver.py`、`tools/nd.py` |
| C14 | `schema_version = 2`、按剖面可选节、删手抄 `order`（全部 7/7 产品已迁 v2，0 手抄 order） | ENFORCED | `tools/product_manifest.py`、`tools/lib/config_solver.py`、`tools/checks/check_product_toml_schema.py`、`tools/nd.py` |
| C15 | 消费者定义极小端口（≤4 方法）表达业务动作 | ENFORCED | `tools/checks/check_public_structs.py`、`tools/checks/check_port_bindings.py`、`tools/checks/check_build_visibility.py` |
| C16 | 基数分流：1 静态 / ≥2 const 表 / 跨分区 POD ABI | ENFORCED | `tools/checks/check_port_bindings.py`、`tools/checks/check_units.py`、`tools/checks/check_layers.py` |
| C17 | 端口随能力增长；新增端口必须登记消费者/时限/形态 | ENFORCED | `tools/checks/check_port_registry.py`、`docs/port-registry.md` |
| C18 | 禁通用 device 模型/驱动注册表/vtable 总线/运行期探测 | ENFORCED | `tools/checks/check_drivers.py`、`tools/checks/check_legacy_symbols.py`、`tools/checks/check_layers.py` |
| C19 | 例外必须评审登记且最小范围 | ENFORCED | `tools/checks/check_exception_registry.py`、`docs/exception-registry.md` |
| C20 | 聚合不透明定长 storage，不变量可证 | ENFORCED | `tools/checks/check_public_structs.py`、`tools/checks/check_user_alloc.py`、`tools/check_formal.sh` |
| C21 | 一页上下文图；`common` 禁杂物桶，新增须评审 | ENFORCED | `tools/checks/check_context_map.py`、`docs/design/context-map.md` |
| C22 | `profiles`→`domains` 判据；禁止为占比搬代码 | ENFORCED | `tools/checks/check_domain_target_drift.py`、`tools/checks/check_modules.py` |
| C23 | 禁止事件总线/仓储框架类 DDD 仪式层 | ENFORCED | `tools/checks/check_public_structs.py`、`tools/checks/check_layers.py` |
| C24 | 跨聚合编排显式落在 services/组合根；禁文档代码不一致 | ENFORCED | `tools/check_doc_evidence.py`、`tools/checks/check_domain_definitions.py` |
| C25 | 无驱动模型治理靠名录/矩阵/契约/漂移报警 | ENFORCED | `tools/checks/check_drivers.py`、`tools/checks/check_board_contract_drift.py` |
| C26a | board 同名文件禁止静默漂移，差异登记基线 | ENFORCED | `tools/checks/check_board_contract_drift.py` |
| C26b | 全仓同名重复 `board/*.c` 清零：17 个 V8500 副本已上收/去重；2 个 MCXN947 `board.c` 上收为共享 `nd_mcxn947_board.h` 并保留产品薄文件 `bms_board.c`/`arc_board.c`，重复源棘轮基线为空 | ENFORCED | `tools/checks/check_board_duplicate_sources.py`、`tools/checks/board_duplicate_sources_baseline.json` |
| C26c | board 数据化 + 总线/DMA 冲突静态校验 | ENFORCED | `tools/checks/check_board_static_resources.py` |
| C27 | 驱动行为契约套件，11/11 驱动契约测试覆盖已落地 | ENFORCED | `tools/checks/check_driver_contracts.py`、`tests/unit` |
| C28 | 热路径 `<= 4` 跳与递归静态门禁（drivers + components/core） | ENFORCED | `tools/checks/check_call_depth.py` |
| C29 | 禁 `nd_rtos_*`；RTOS 内核置 `infra/third_party/` 或外部锁定 manifest | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_platform_boundary.py`、`tools/checks/check_multi_soc_matrix.py` |
| C30 | 一产品一 RTOS 不切换；target 直接 include 具体 RTOS | ENFORCED | `tools/checks/check_rtos_targets.py`、`tools/checks/check_multi_soc_matrix.py`、`tools/checks/check_platform_boundary.py` |
| C31 | `domains/`、`components/` 禁 include RTOS 头 | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_platform_boundary.py`、`tools/checks/check_multi_soc_matrix.py` |
| C32 | 换 RTOS 复制 target 无适配层；任务/队列/信号量静态分配 | ENFORCED | `tools/checks/check_platform_boundary.py`、`tools/checks/check_user_alloc.py`、`tools/checks/check_multi_soc_matrix.py` |
| C33 | 禁通用 HAL/运行期 SoC 探测；厂商 HAL 原样 `infra/soc/` | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_platform_boundary.py`、`tools/checks/check_drivers.py` |
| C34 | 新 SoC/board 移植在组合根，缺实现编译失败，host 用假 board | ENFORCED | `tools/checks/check_platform_boundary.py`、`tools/checks/check_build_visibility.py`、`tools/checks/check_port_bindings.py` |
| C35 | 共享层禁 include 厂商头，平台能力只经 target 端口 | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_platform_boundary.py` |
| C36 | 板外器件驱动自定总线端口，只懂器件寄存器/时序 | ENFORCED | `tools/checks/check_drivers.py`、`tools/checks/check_layers.py` |
| C37 | 驱动状态定长不透明多实例，禁全局单例 | ENFORCED | `tools/checks/check_public_structs.py`、`tools/checks/check_mutable_globals.py`、`tools/checks/check_drivers.py` |
| C38 | 慢器件驱动必须 async start/step，一步至多一总线事务 | ENFORCED | `tools/checks/check_drivers.py`、`tools/checks/check_soc_bounded_waits.py` |
| C39 | 换 SoC 驱动零改动，禁 `#ifdef 某SoC`/直调 HAL/RTOS | ENFORCED | `tools/checks/check_drivers.py`、`tools/checks/check_platform_boundary.py`、`tools/checks/check_layers.py` |
| C40 | 驱动验收：host 假总线单测 + 契约测试 + 名录登记 | ENFORCED | `tools/checks/check_drivers.py`、`tools/checks/check_units.py`、`tests/unit/`（契约套件见 C27） |
| C41 | 三级分工：硬实时直通/软实时队列/后台队列 | ENFORCED | `tools/checks/check_rt_blocking.py`、`docs/rt-blocking-checklist.md` |
| C42 | 队列定长有界静态 0 malloc，POD 描述符，禁拷贝大块（存储队列与调度队列已落地） | ENFORCED | `tools/checks/check_store_queue.py`、`components/core/rt_sched/nd_rt_sched.h`、`formal/cbmc/rt_sched.c` |
| C43 | 满策略五选一、合并优先、丢弃计数、禁静默丢（S0 背压已证明） | ENFORCED | `tools/checks/check_store_queue.py`、`formal/cbmc/store_queue.c` |
| C44 | 按时限域分队；裸机/RTOS 双宿主同代码 | ENFORCED | `components/core/rt_sched/nd_rt_sched.c`、`tests/unit/test_rt_sched_events.c` |
| C45 | 步进预算/handler max_time 实测进门禁，水位/丢弃/耗时可见 | ENFORCED | `components/core/rt_events/nd_rt_events.c`、`tests/unit/test_rt_sched_events.c`、`tools/checks/check_rt_blocking.py` |
| C46 | 完成通知默认静态 `done_event_id`/事件位/轮询，禁任意回调 | ENFORCED | `components/core/rt_sched/nd_rt_sched.h`、`components/core/rt_events/nd_rt_events.h`、`tests/unit/test_rt_sched_events.c` |
| C47 | 事件五分类必须落地 | ENFORCED | `components/core/rt_events/nd_rt_events.h`、`tests/unit/test_rt_sched_events.c` |
| C48 | 异步完成携带 `generation` 代次号防迟到 | ENFORCED | `components/core/rt_events/nd_rt_events.c`、`formal/cbmc/rt_sched.c` |
| C49 | 驱动步进禁 delay 轮询/无界忙等超时 | ENFORCED | `tools/checks/check_drivers.py`、`tools/checks/check_soc_bounded_waits.py` |
| C50 | 主环禁同步存储/网络/delay/忙等；掉电紧急路径须能量账 | ENFORCED | `tools/checks/check_rt_blocking.py`、`docs/rt-blocking-checklist.md` |
| C51 | `step` 状态机唯一内核，同步仅带截止期薄壳，禁两套状态机 | ENFORCED | `tools/checks/check_sync_wrapper.py` |
| C52 | 禁异步框架层；队列 + 步进即全部机制 | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_modules.py` |
| C52a | A 档预算准入主循环（declared_max_us+guard/衰减实测/老化/overrun/slip/70% 线） | ENFORCED | `components/core/rt_sched/nd_rt_sched.c`、`formal/cbmc/rt_sched.c`、`tests/unit/test_rt_sched_events.c` |
| C52b | 一条命令全量 dump 队列与 handler 可见性指标 | ENFORCED | `components/core/rt_events/nd_rt_events.c`、`tests/unit/test_rt_sched_events.c` |
| C53 | 存储 S0–S4 分级，永远后台级 | ENFORCED | `tools/checks/check_store_queue.py`、`formal/cbmc/store_queue.c` |
| C54 | 慢等待必须离开主循环（异步存储队列与全仓阻塞扫描已落地） | ENFORCED | `tools/checks/check_store_queue.py`、`tools/checks/check_rt_blocking.py` |
| C55 | 擦除不在写路径；预擦池/后台回收/双槽+CRC+代际 | ENFORCED | `tools/checks/check_store_queue.py`、`formal/cbmc/store_queue.c` |
| C56 | RAM 影子延迟合并，同记录只写最新 | ENFORCED | `tools/checks/check_store_queue.py`、`formal/cbmc/store_queue.c` |
| C57 | 掉电路径能量账（EEPROM 5 ms/页、有界写、单快照提交、分阶段喂狗与编译期断言）；硬件保持电容待 HIL | ENFORCED（静态与 sim 能量账门禁）/ HIL-PENDING（真实保持电容） | `tools/checks/check_brownout_budget.py`、`docs/design/timing-budget.md` |
| C58 | `product.toml` `[[storage_wear]]` 寿命账校验已落地；运行时磨损全量仍待建 | ENFORCED（schema/寿命账门禁）/ PLANNED-M2（运行时磨损账） | `tools/product_manifest.py`、`tools/lib/config_solver.py`、`tools/checks/check_product_toml_schema.py` |
| C59 | sim 注入器件时序模型（5ms/3ms/200ms 已落地）；发布门抖动直方图由 8 桶整数直方图组件与证据门禁闭合 | ENFORCED（sim 时序模型 + 抖动直方图组件与门禁）/ HIL-PENDING（G5 真机台架实测） | `tools/checks/check_store_queue.py`、`tests/sim/store_timing_model.c`、`components/core/rt_timing/nd_jitter_hist.c`、`tests/hil/schema.py`、`tests/hil/run_hil_suite.py`、`tools/checks/check_hil_readiness.py` |
| C60 | 消费者存储端口异步 submit/step（队列端口与全仓阻塞扫描已落地） | ENFORCED | `tools/checks/check_store_queue.py`、`tools/checks/check_rt_blocking.py`、`docs/port-registry.md` |
| C61 | 采样面/计算面分离，DMA 乒乓，ISR 只交接块描述符 | ENFORCED | `components/core/sample_block/nd_sample_block.c`、`tools/checks/check_sample_block.py`、`tests/unit/test_sample_block_dwt.c` |
| C62 | 块长写进 `product.toml`，快慢通道分离 | ENFORCED（采样块描述符块长字段与快慢通道契约）/ PLANNED-M2（product.toml 块长声明待产品接入） | `components/core/sample_block/nd_sample_block.h`、`tools/checks/check_sample_block.py` |
| C63 | 实时分级/优先级进 `product.toml`，临界区实测，禁无分析反转 | ENFORCED（调度优先级老化 + 周期/临界区软件审计门禁；7 个非遗留产品与最小示例共 8 份 manifest 已声明 `[realtime]`，IDIS 登记 `rtc_events`/`store_queue` 队列预算）/ HIL-PENDING（G5 真芯片 DWT 与临界区实测） | `components/core/rt_sched/nd_rt_sched.c`、`components/core/rt_timing/nd_rt_timing.c`、`tools/checks/check_wcet_evidence.py` |
| C64 | 过载必须显式丢弃策略与 deadline-miss 计数 | ENFORCED | `tools/checks/check_sample_block.py`、`formal/cbmc/sample_block.c` |
| C65 | `wcet_us` 必须有 DWT 实测支撑，禁只声明不测量 | ENFORCED（DWT/mcycle 测量桩 + hw_backed 诚实区分 + [realtime] 证据门禁）/ HIL-PENDING（G5 真芯片 DWT 实测） | `components/core/rt_timing/nd_cycle_counter.h`、`components/core/rt_timing/nd_rt_timing.c`、`tools/checks/check_wcet_evidence.py`、`tests/unit/test_sample_block_dwt.c` |
| C66 | 强实时直连例外通道必须登记路径/预算/测量 | ENFORCED | `tools/checks/check_wcet_evidence.py`、`docs/direct-bypass-registry.md`、`tools/checks/check_rt_blocking.py` |
| C67 | 采样率升档计算前移；双核 AMP 传块描述符不传字节流 | ENFORCED | `components/core/sample_block/nd_sample_block.c`、`tools/checks/check_sample_block.py` |
| C68 | 覆盖矩阵诚实，禁止夸大非 Linux 嵌入式覆盖 | ENFORCED | `tools/check_doc_evidence.py`、`tools/generate_status_report.py --verify`、`tools/checks/check_multi_soc_matrix.py` |
| C69 | `nd new` 五类脚手架与第 4/5 条新产品线（`bldc_pump`/`env_monitor`）零中心白名单自动发现演练已落地；夜间/墙钟计时仍待建 | ENFORCED（nd new 五类脚手架 + 5 产品线/8 产品交付 KPI 门禁）/ PLANNED-M1（墙钟计时） | `tools/nd.py`、`tools/lib/scaffold.py`、`tools/checks/check_scaffold_kpi.py`、`tools/checks/check_delivery_kpi.py` |
| C70 | 密码/TLS/复杂栈禁自研；M0 极简档允许 CBMC 证明件并存选型 | PLANNED-M3 | `tools/checks/check_third_party_isolation.py`、`tools/checks/check_dlms_conformance.py` |
| C71 | 引入件逐仓核许可，宽松进 SBOM/SOUP，GPL 仅借机制/clean-room | ENFORCED | `tools/checks/check_soup_license.py`、`tools/generators/gen_sbom.py`、`docs/security/sbom.cdx.json` |
| C72 | 第三方栈隔离区，禁类型漏进 `domains/`，边界是端口 | ENFORCED | `tools/checks/check_layers.py`、`tools/checks/check_platform_boundary.py`、`tools/checks/check_domain_contracts.py` |
| C73 | 无锚点硬件禁宣称产品；四级证据分开写 | ENFORCED | `tools/generate_status_report.py --verify`、`tools/check_doc_evidence.py` |
| C74 | 功能安全/法制/独立评估域有界宣称 | ENFORCED | `tools/check_doc_evidence.py`、`tools/checks/check_risk_register.py` |
| C75 | `[safety] tier` 进 `product.toml`，L0–L3 门禁随级升级 | ENFORCED | `tools/checks/check_safety_tier.py`、`tools/product_manifest.py`、`tools/checks/check_default_password.py`、`tools/checks/check_constant_time_compare.py` |
| C76a | 禁硬编码默认口令；口令/MAC/HLS 常数时间比较 | ENFORCED | `tools/checks/check_default_password.py`、`tools/checks/check_constant_time_compare.py` |
| C76b | 禁自研密码信封替代审计库 | PLANNED-M3 | `tools/checks/check_crypto_envelope.py` |
| C77 | EU CRA 绑定 market+tier；L0 无默认口令/常量时间/签名启动 OTA 底线 | ENFORCED | `tools/checks/check_safety_tier.py`、`tools/generators/gen_sbom.py`、`tools/generators/gen_evidence_pack.py` |
| C78 | 证据包随 CI 生成，证据是产品一部分 | ENFORCED | `tools/generators/gen_evidence_pack.py` |
| C79 | 永远单主干，禁产品线分支/长期 release；RC 例外 `<= 2` 周 | ENFORCED | `tools/checks/check_branch_policy.py`、`tools/nd.py` |
| C80 | 差异阶梯，共享层禁 `#ifdef 客户X` | ENFORCED | `tools/checks/check_customer_ifdefs.py` |
| C81 | 未选 component 不进镜像，零 ROM 成本 | ENFORCED | `tools/checks/check_product_component_usage.py`、`tools/checks/check_product_callers.py`、`tools/product_manifest.py --check-all` |
| C82 | 发布即 tag `rel/<line>/<product>/vX.Y.Z`，主干 commit，hotfix 先主干 | ENFORCED | `tools/nd.py`（`nd release tag` / `check:release-tag-tool`）、`tools/lib/release_tag.py`、`tools/checks/check_ci_registry.py` |
| C83 | 客户定制三档（overlay/私有 target 仓/插件 ABI） | ENFORCED | `tools/checks/check_customer_overlay.py` |
| C84 | 分支寿命提醒已落地（`>3` 天告警）；Branch-by-Abstraction/expand-contract 仍待建 | ENFORCED（分支寿命提醒）/ PLANNED-M1（其余） | `tools/nd.py`（`nd branch check`）、`tools/checks/check_affected_ci.py` |
| C85 | 受影响测试选择与 L0–L3 计划/合并队列部分已落地；tree-sheriff/完整队列切换待建 | ENFORCED（受影响选择与 L0-L3 计划）/ PLANNED-M1（其余） | `tools/nd.py`、`tools/lib/affected.py`、`tools/checks/check_affected_ci.py`、`tools/ci_matrix.py`、`.github/workflows/ci.yml` |
| C86 | 痛的解法永远不是分支（受影响选择/tag 证据/overlay/小步/数据化） | ENFORCED | `tools/nd.py`、`tools/checks/check_delivery_kpi.py`、`tools/lib/affected.py`、`tools/lib/release_tag.py`、`tools/lib/scaffold.py`、`tools/checks/check_customer_overlay.py`、`tools/checks/check_branch_policy.py` |
| C87 | 3 天口径与诚实分档（`docs/delivery-kpi.md` 三档记录 + `bldc_pump`/`env_monitor` 实测演练 + G5 `pending_hil` 诚实边界） | ENFORCED | `tools/checks/check_delivery_kpi.py`、`docs/delivery-kpi.md` |
| C88 | 五类脚手架、首构建计时、nd flash+rtt、v2 求解/explain、最小示例、名录与联调向导全部落地 | ENFORCED | `tools/nd.py`、`tools/lib/scaffold.py`、`tools/lib/flasher.py`、`tools/lib/config_solver.py`、`tools/checks/check_scaffold_kpi.py`、`tools/checks/check_product_toml_schema.py`、`tools/checks/check_minimal_example.py`、`tools/generators/gen_catalog.py` |
| C89 | 禁中心硬编码白名单拒绝新行业，靠目录发现（13 核心模块仅作防删底线） | ENFORCED | `tools/lib/modules.py`、`tools/checks/check_modules.py`、`tools/generators/new_module.py` |
| C90 | 首构建 <60s 计时 KPI、分支寿命提醒与交付 KPI 门禁已进门禁；夜间/验收/3 天挑战墙钟计时仍待建 | ENFORCED（首构建 <60s KPI/分支提醒/交付 KPI 门禁）/ PLANNED-M1（墙钟计时） | `tools/checks/check_scaffold_kpi.py`、`tools/checks/check_delivery_kpi.py`、`tools/nd.py`、`tools/checks/check_affected_ci.py` |
| C91 | 文档是任务手册；状态数字必须与代码一致，过期即缺陷 | ENFORCED | `tools/check_doc_evidence.py`、`tools/generate_status_report.py --verify`、`tools/checks/check_acceptance_matrix.py`、`tools/generators/gen_catalog.py` |
| C92 | 验证资产共享；新增领域必须带不变量证明或不可证说明 | ENFORCED | `tools/checks/check_formal_docs.py`、`tools/check_formal.sh`、`tools/checks/check_fuzz.sh`、`tools/checks/check_acceptance_matrix.py` |
| C93a | 必须有 Proved / Not Proved 声明 | ENFORCED | `tools/check_doc_evidence.py`、`docs/PROVED-NOT-PROVED.md` |
| C93b | 覆盖率门禁必须有（真实 gcc --coverage + gcov 自检） | ENFORCED | `tools/checks/check_coverage.py`、`.github/workflows/static-analysis.yml` |
| C94 | 门禁分级（L0–L3 计划）与受影响测试选择 | ENFORCED | `tools/nd.py`（`nd check --affected`）、`tools/lib/affected.py`、`tools/checks/check_affected_ci.py`、`tools/ci_matrix.py`、`.github/workflows/ci.yml` |
| C95 | 验证资产分 `REFERENCE`/`LEGACY` 两档共享 | ENFORCED | `tools/checks/check_verification_tiers.py`、`docs/verification-tiers.md` |
| C96 | HIL 是发布门，pending 禁宣称量产就绪 | ENFORCED | `tools/generate_status_report.py --verify`、`tools/checks/check_risk_register.py`、`status.json`（G5 6 项 pending） |
| C97 | 文档宣称与代码不一致是缺陷；计数类可脚本复现 | ENFORCED | `tools/check_doc_evidence.py`、`tools/checks/check_acceptance_matrix.py` |
| C98 | 例外必须登记条款/理由/范围/失效条件 | ENFORCED | `tools/checks/check_exception_registry.py`、`docs/exception-registry.md` |
| C99 | 待定项由负责人拍板，拍板前只记录后果 | ENFORCED | `tools/check_doc_evidence.py`（禁止预设结论性过期宣称） |
| C100 | 规范修订必须走主干 PR 与代码同仓同审 | ENFORCED | `tools/checks/check_ci_registry.py`、`GOVERNANCE.md` 合并流程 |
