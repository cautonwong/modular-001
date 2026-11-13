# IDIS P3 设计决策记录

状态：2026-11-11。只记录准备工作需要的决策，不记录实现细节。

## 1. 已接受

| ID | 决策 | 理由 | 影响 |
|---|---|---|---|
| D1 | COSEM 类和 OBIS 数值只在 `targets/idis_ip_meter/` | DLMS 组件保持通用，其他产品不背 IDIS 对象 | 所有类处理器和 `nd_idis_ids.h` 放 target |
| D2 | DLMS 只定义 `nd_cosem_port_t`，target 实现 port | DLMS 不依赖 target，类分派由 target 决定 | `components/protocol/dlms` 没有类表和对象表 |
| D3 | port 按 `switch (class_id)`，类按 OBIS 分支 | 避免对象表、索引和二分查找 | 新增对象改对应类文件 |
| D4 | 现有 domain/component 只做加法 API、新模块或 target adapter | 698/645 产品继续使用旧契约 | 不改旧结构体、默认值和持久化布局 |
| D5 | target 类可以调 domain、端口或 infra | target 是组合根，能看到全部层 | 跨 target 复用或 host 测试时加 adapter/port |
| D6 | 安全实现放在阶段 4，不放进准备工作 | 准备工作只定边界和可行性 | 现在只冻结 crypto port、密钥所有权和测试计划 |
| D7 | 长期密钥优先放 ESAM，EEPROM 只放非密钥配置 | 复用现有安全硬件 | 需要确认 ESAM 容量和接口 |
| D8 | 帧计数器由 target 安全适配器拥有 | 计数器要跨掉电持久化，不能放 DLMS 临时上下文 | TX 发送前持久化；RX 校验后、处理前持久化 |
| D9 | Profile 记录版本 2，双 metadata、CRC16、单写者 | 掉电恢复和主副本损坏可恢复 | EEPROM/SPI 布局按 64 字节 metadata 区 |
| D10 | EEPROM 放参数、电能、告警；SPI flash 放 profile 和日志 | 按容量和擦写特性分工 | 具体偏移由 target 定 |
| D11 | 任务上下文修改状态，ISR 只投递事件 | 避免 ISR 和任务共享可变状态 | 共享状态用短临界区或单写者 |
| D12 | 105 用 phase 1..3，合计用 phase 0 | 104/105 共用 measurement 形状 | 105 需要真实三相 adapter |
| D13 | 网络/M-Bus 只通过 `nd_ip_port_t`/`nd_mbus_link_t` 暴露 | COSEM 类不依赖具体栈 | target 绑定 lwIP/G3/PPP/M-Bus |
| D14 | AARQ/AARE 先支持 LN/no ciphering | 先满足 IDIS 当前路径，SPN/加密后续加 | 不声称完整 ACSE 一致性 |
| D15 | domain 拥有语义状态和契约，target 只做 OBIS 到 domain 的映射 | 1979 条成员里 1749 条需要 domain 语义；只做 DLMS 会让属性和方法没有状态来源 | domain 不出现 OBIS/class_id/A-XDR；target 类只调用 domain/port |
| D16 | IDIS 改动必须 additive，并且只落在 IDIS target 或新增 domain 契约 | monorepo 里 698/645 产品并行，不能让一条产品线改另一个产品线的行为 | 共享组件只加 API；旧结构/默认值/持久化布局不变；每个产品独立 target 和测试 |

## 2. 待确认

| ID | 问题 | 需要的证据 | 阻塞 |
|---|---|---|---|
| Q1 | ESAM 是否支持 GUEK/GUBK/GAK/HLS secret 的存储和运算 | ESAM 容量、命令集、访问时间 | D7 |
| Q2 | AES-GCM/SHA-256/ECDSA 在 Cortex-M0 的时间和 RAM | 实测或厂商数据 | 阶段 4 |
| Q3 | HLS GMAC/SHA-256/ECDSA 的精确密钥派生和 challenge 流程 | Green Book 9.2.7.4 + 标准向量 | 阶段 4 |
| Q4 | 每个 profile 的 slot size 和总容量 | 13/240/960/1152 条预算 | profile 实现 |
| Q5 | 105 计量前端型号、采样率、校准 | 硬件和板级数据 | 105 |
| Q6 | Ethernet/G3/GPRS/M-Bus 模块和栈 | 选型和 RAM 预算 | 阶段 7/9 |
| Q7 | Activity Calendar/Script 的完整状态模型 | IDIS 用例和 Blue Book | 阶段 6 |
| Q8 | C1 熔丝监视 IC21/IC5 冲突 | Hexing/IDIS 确认 | 3 个 OBIS |
| Q9 | MDI/镜像/M-Bus profile 脚本动作 | 供应商确认 | 脚本引擎 |

## 3. 决策规则

1. 共享组件改动必须对所有产品成立，旧函数、旧结构、旧默认值、旧持久化布局不变。
2. 新状态优先放 target；只有通用业务语义才进 domain。
3. 接口先冻结，再写实现；spike 代码不直接当产品代码。
4. 任何安全决策必须能落到测试向量和持久化顺序。
5. 任何硬件决策必须带 RAM/flash 预算。

## 4. 对准备工作的含义

准备工作到 D1 到 D16 有书面结论、Q1 到 Q9 有 owner 和证据计划时，才算完成。现在 D1 到 D16 已记录，Q1 到 Q9 仍未关闭。
