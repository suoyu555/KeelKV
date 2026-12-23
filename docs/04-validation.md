# 0.1 原型验证记录

运行环境为 Linux x86-64、GCC 14.2.0、Python 3.12.16。以下是本地运行结果，仓库附带的 GitHub Actions 配置尚未在远端运行。

| 验证项 | 样本与判据 | 结果 |
| --- | --- | --- |
| API | 最大键值、越界输入、二进制、空值、缺失键 | 通过 |
| 参照模型 | 种子 73，17 个键，500 次操作，20 次重开 | 通过 |
| 进程崩溃 | put 返回后子进程触发 SIGKILL，重开读取最后一条写入 | 通过 |
| 短写 | RLIMIT_FSIZE 只允许再写 7 字节，随后触发 EFBIG，拒绝继续读写 | 通过 |
| 协议与锁 | Python 独立编码比对、缺失文件行为和锁竞争 | 通过 |
| 尾部截断 | 写入帧 25 个位置、删除帧 22 个位置，含空前缀和完整帧两端 | 通过 |
| 损坏保护 | 两帧共 48 个字节，各翻转最低位一次，另测非法前缀和 3 个越界头 | 通过 |
| 内存访问与未定义行为 | AddressSanitizer 和 UndefinedBehaviorSanitizer 重跑以上测试 | 通过 |

复现命令为 make test、make demo 和 make sanitize。本地隔离环境拒绝 LeakSanitizer 挂起进程线程，默认检测器运行在退出阶段报错。此处使用以下命令单独关闭泄漏检测后重跑，未验证内存泄漏。默认构建和 CI 均保留原设置。

```sh
ASAN_OPTIONS=detect_leaks=0 make sanitize
```

样本覆盖有限。未验证断电、文件系统写入乱序、远程文件系统、ARM64、跨主机一致性或长时间压力。SIGKILL 后内核仍然运行，字节截断实验由脚本构造，两者都不能代替物理断电实验。

## 更名兼容性

KeelKV 保留原 AX01 格式。更名后重新执行 make test、make demo 和关闭 LeakSanitizer 的 make sanitize，均通过。另用 AxiomDB 0.1 写入一个键，再用 KeelKV 读取及覆盖，最后使用旧版程序读取新值，两次读取均通过，完整日志校验通过。

## v0.1.0-alpha 发布准备

2026-12-23 重新从上一版归档构建，源码、构建脚本、CI 配置和测试文件逐字节对比一致。make test、make demo、ASAN_OPTIONS=detect_leaks=0 make sanitize 均通过。发布候选包仅包含源码、测试及文档。远端 CI 仍需在 GitHub 验证。
