# 主循环卡顿点自查表（24 行）

门禁：`tools/checks/check_rt_blocking.py`。凡在 `components/core/`、`domains/` 的非冷函数
或任意 `*_step` / `*_poll` / `*_isr` / `app_core.c` 热函数中出现下表调用即失败；冷启动
`init`/`boot` 与掉电紧急路径 `PowerOff_Save_data` 显式放行。异步替代统一走队列 + 步进。

| 编号 | 卡顿点 | 典型写法 | 处理 |
| ---: | --- | --- | --- |
| 1 | 毫秒忙等 | `delay_ms(` | 改异步 step 计时 |
| 2 | 微秒忙等 | `delay_us(` | 改异步 step 计时 |
| 3 | 板级微秒等待 | `mcu_delay_us(` | 移出热路径或改 DMA 完成 |
| 4 | FreeRTOS 睡眠 | `vTaskDelay(` | 移出主循环 |
| 5 | ThreadX 睡眠 | `tx_thread_sleep(` | 移出主循环 |
| 6 | Zephyr 睡眠 | `k_sleep(` | 移出主循环 |
| 7 | POSIX 微秒睡眠 | `usleep(` | 禁止于嵌入式主循环 |
| 8 | POSIX 秒睡眠 | `sleep(` | 禁止于嵌入式主循环 |
| 9 | 同步 EEPROM 写 | `nd_eeprom_write(` | 走 store queue S0-S4 |
| 10 | 同步 SPI Flash 写 | `nd_mx25l3206e_write(` | 走预擦池异步写 |
| 11 | 同步 EEPROM 擦除 | `nd_eeprom_erase(` | 后台预擦 |
| 12 | 同步 SPI Flash 擦除 | `nd_mx25l3206e_erase(` | 后台预擦 |
| 13 | 同步 SPI 读 | `nd_mx25l3206e_read(` | 后台步进读取 |
| 14 | 同步 EEPROM 读 | `nd_eeprom_read(` | 后台步进读取 |
| 15 | 主循环同步协议发送 | 阻塞写串口 | 队列 + DMA/中断 |
| 16 | 主循环同步网络连接 | 阻塞 connect/send | 后台队列 + 步进 |
| 17 | 主循环等待 ESAM | 同步 transceive | 异步 start/step |
| 18 | ISR 内延迟 | ISR 调 `delay_*` | ISR 只交接描述符 |
| 19 | ISR 内存储写 | ISR 调同步写 | 投递后台队列 |
| 20 | 无界忙等 | `while` 无超时 | 驱动超时上限门禁 |
| 21 | 轮询等待器件 | `_poll` 内 delay | 改事件/完成位 |
| 22 | 掉电路径误用普通延迟 | 普通热路径同步写 | 掉电路径单独能量账 |
| 23 | 初始化后仍走同步包装 | 运行期调同步 wrapper | 运行期强制 async 端口 |
| 24 | 新热路径未登记 | 任意新增阻塞调用 | 本门禁直接拒绝 |
