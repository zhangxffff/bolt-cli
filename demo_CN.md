# Demo Template

## Name

Bolt CLI — 基于 Bolt 的轻量级分析引擎 CLI

## Link to Idea

- [Bolt CLI — 基于 Bolt 的轻量级分析引擎 CLI](<idea-link>)

## Link to Repository

- https://github.com/zhangxffff/bolt-cli
- https://github.com/zhangxffff/ClickBench.git

## Presentation Content

### 1. 这个工作解决了什么问题

Bolt 已经有了较强的执行引擎，但一直缺少一个轻量、面向开发者的 SQL
入口。原来的几个替代方案都不理想：

- Spark 太重，不适合快速做开发内环调试。
- DuckDB 这类外部引擎虽然方便，但它们不能验证 Bolt 自己的语义和执行路径。
- 引擎侧单元测试虽然精确，但它们不是一个真实的 SQL 工作流。

Bolt CLI 用一条可重复的路径补上了这个缺口：

`SQL -> DataFusion -> Substrait -> bolt-cli rewrite -> Bolt -> results`

### 2. 为什么最后拆成了独立仓库

这项工作一开始是在 `bolt` 仓库里推进的，但边界后来变得非常清楚：

- `bolt` 应该继续专注于执行引擎和规范化的 Substrait 支持。
- `bolt-cli` 应该负责用户侧 SQL 工作流、DataFusion 集成、兼容性 rewrite、测试
  harness 和运维文档。

这个拆分让架构边界更清晰，也让兼容层可以独立演进，而不会悄悄扩大引擎本身的
契约。

### 3. 核心架构

系统按职责明确拆分：

```text
                           +----------------------+
                           |      用户 SQL        |
                           |   CLI 请求 / 参数    |
                           +----------+-----------+
                                      |
                                      v
                    +-----------------+-----------------+
                    |       bolt-cli C++ 层            |
                    | 请求处理 / helper client         |
                    | validator / rewrite / runtime    |
                    +-----------------+-----------------+
                                      |
                                      v
                    +-----------------+-----------------+
                    |     Rust helper (DataFusion)      |
                    | SQL planning / Substrait 导出     |
                    | sqllogictest-side planning        |
                    +-----------------+-----------------+
                                      |
                                      v
                    +-----------------+-----------------+
                    |       Substrait 计划边界          |
                    | DataFusion 形状 -> rewrite 后的   |
                    | Bolt-compatible Substrait         |
                    +-----------------+-----------------+
                                      |
                                      v
                    +-----------------+-----------------+
                    |            bolt engine            |
                    | Substrait converter / execution   |
                    | connector runtime / expressions   |
                    +-----------------+-----------------+
                                      |
                                      v
                           +----------+-----------+
                           |        查询结果      |
                           |    json / table 输出 |
                           +----------------------+
```

```text
边界归属

bolt-cli : SQL -> DataFusion -> helper 协议 -> rewrite -> validation
bolt     : compatible Substrait -> plan conversion -> execution
```

```text
旁路验证面

ClickBench harness    -> 真实分析型工作负载
sqllogictest runner   -> 广覆盖兼容性增长循环
```

### 4. 已经实现了什么

这个项目已经不再是一个 stub。当前实现更适合用一张分层能力图来理解：

```text
+--------------------------------------------------------------+
| 用户侧能力                                                    |
| bolt-cli binary | --table | --dump_substrait | json | table  |
+--------------------------------------------------------------+
| Planning 与兼容层                                             |
| Rust/DataFusion helper | Substrait 导出 | validator          |
| rewrite / lowering | 稳定诊断输出                            |
+--------------------------------------------------------------+
| 执行层                                                        |
| Bolt runtime glue | Bolt engine | table 绑定                 |
| 基于 connector 的本地文件读取                                |
+--------------------------------------------------------------+
| 验证与运维                                                    |
| ClickBench harness | sqllogictest runner | coverage loops    |
| machine-readable ledger | CI smoke 路径                      |
+--------------------------------------------------------------+
| 文档与项目记忆                                                |
| roadmap docs | checkpoint docs | archive docs                |
+--------------------------------------------------------------+
```

### 5. 主要工程策略

整个工程策略可以概括成两条互补主线：

```text
主线 A：sqllogictest coverage-first loop

扫描语料
   |
   v
选择高收益 pattern
   |
   v
补最小支持
   |
   v
统计 +pass / +runnable
   |
   v
记录 zero-gain front
   |
   v
继续下一轮
```

```text
主线 B：ClickBench ledger-driven repair

跑完整语料
   |
   v
按 family 聚合失败
   |
   v
修 rewrite 或 bolt runtime
   |
   v
再次全量运行
   |
   v
重新分类剩余 gap
```

这里最关键的变化是：

```text
旧方式：feature-first
  -> 在狭窄功能点上停留太久

新方式：coverage-first
  -> 先打最高收益 pattern
  -> 用数字衡量效果
  -> front 进入 zero-gain 就停止
```

这个变化非常关键，也是兼容性覆盖能持续增长的主要原因。

在文档化 checkpoint 上，扩展后的 DataFusion sqllogictest 语料状态是：

- `12,643` 条 matched / passed
- `17,262` 条尚未通过

这很重要，因为它说明项目已经不是原型阶段了，而是已经形成了一个规模明确、可度量、
并且有清晰剩余工作面的兼容层。

这些尚未通过的 sqllogictest case 也继续细分成了更具体的工作面：

- `8,435` `result_mismatch + frontend_gap`
- `4,973` `result_mismatch + runtime_error`
- `2,424` `result_mismatch + pass`
- `629` `invalid_json_contract`

这里的术语含义是：

- `frontend_gap`：SQL 没有成功变成 Bolt 可执行的兼容计划。
- `runtime_error`：查询已经进了执行阶段，但在 Bolt 运行期失败。
- `result_mismatch`：查询执行成功了，但结果和 sqllogictest 期望不一致。
- `invalid_json_contract`：`bolt-cli` 没有返回 runner 期望的稳定结构化 JSON。

ClickBench 的处理方式不同。它不是一个“广覆盖”的面，而是一个更聚焦的引擎验证面。

在文档化的稳定 checkpoint 上，ClickBench 当前状态是：

- `27` 条查询通过
- `16` 条查询尚未通过
  - `13` 条是 `runtime_gap`
  - `3` 条是 `converter_gap`

这说明项目已经不再停留在 synthetic smoke 验证阶段，而是已经能够端到端执行一部分
真实的分析型工作负载。

这里的术语含义是：

- `runtime_gap`：查询已经通过 planning 和 conversion，但在 Bolt 执行期或运行时表达式
  处理阶段失败。
- `converter_gap`：查询更早失败，失败点在把 rewrite 后的 Substrait plan 转成 Bolt 可执行
  计划的阶段。

最新的单线程 ClickBench 对比，也给出了当前已支持查询集合上的一个性能快照：

- 支持的 ClickBench 查询数从 `15/43` 提升到了 `27/43`
- 下面的 median sum 只统计 `bolt-cli` 成功跑过的 `27` 条，不统计完整的 `43` 条语料
- 在这组 `bolt` 已支持的 `27` 条上：
  - DuckDB 单线程 median sum：`45.415s`
  - DataFusion 单线程 median sum：`135.800s`
  - Bolt CLI median sum：`203.599s`

这意味着 Bolt CLI 目前在已支持的 ClickBench 查询上仍然整体落后于 DuckDB 单线程，
但已经在一部分查询上跑赢了单线程 DataFusion。

已支持查询相对于单线程 DuckDB 和 DataFusion 的汇总如下：

| Query | DuckDB 1T median | DataFusion 1T median | Bolt CLI median | Bolt/DuckDB | Bolt/DataFusion | 说明 |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| Q1 | `0.001s` | `0.001s` | `38.502s` | `38502.00x` | `38502.00x` | 更慢 |
| Q2 | `0.015s` | `0.095s` | `0.442s` | `29.47x` | `4.65x` | 更慢 |
| Q5 | `1.733s` | `2.061s` | `3.031s` | `1.75x` | `1.47x` | 更慢 |
| Q6 | `1.869s` | `3.457s` | `3.653s` | `1.95x` | `1.06x` | 更慢 |
| Q8 | `0.021s` | `0.098s` | `0.455s` | `21.67x` | `4.64x` | 更慢 |
| Q9 | `2.039s` | `2.466s` | `4.023s` | `1.97x` | `1.63x` | 更慢 |
| Q11 | `0.465s` | `0.684s` | `1.123s` | `2.42x` | `1.64x` | 更慢 |
| Q12 | `0.518s` | `0.767s` | `1.369s` | `2.64x` | `1.78x` | 更慢 |
| Q13 | `1.611s` | `2.965s` | `3.263s` | `2.03x` | `1.10x` | 更慢 |
| Q14 | `2.585s` | `3.963s` | `5.284s` | `2.04x` | `1.33x` | 更慢 |
| Q15 | `1.694s` | `2.912s` | `3.605s` | `2.13x` | `1.24x` | 更慢 |
| Q16 | `1.895s` | `2.258s` | `3.241s` | `1.71x` | `1.44x` | 更慢 |
| Q17 | `3.879s` | `5.100s` | `6.798s` | `1.75x` | `1.33x` | 更慢 |
| Q18 | `3.760s` | `5.034s` | `6.274s` | `1.67x` | `1.25x` | 更慢 |
| Q20 | `0.016s` | `0.255s` | `0.333s` | `20.81x` | `1.31x` | 更慢 |
| Q21 | `2.773s` | `6.207s` | `5.351s` | `1.93x` | `0.86x` | **快于 DataFusion** |
| Q22 | `2.347s` | `7.989s` | `6.772s` | `2.89x` | `0.85x` | **快于 DataFusion** |
| Q24 | `0.281s` | `48.642s` | `37.450s` | `133.27x` | `0.77x` | **快于 DataFusion** |
| Q25 | `0.048s` | `2.411s` | `2.382s` | `49.62x` | `0.99x` | **快于 DataFusion** |
| Q26 | `0.693s` | `1.925s` | `1.746s` | `2.52x` | `0.91x` | **快于 DataFusion** |
| Q27 | `0.045s` | `2.435s` | `2.376s` | `52.80x` | `0.98x` | **快于 DataFusion** |
| Q30 | `0.148s` | `2.111s` | `26.731s` | `180.61x` | `12.66x` | 更慢 |
| Q31 | `1.613s` | `3.396s` | `3.703s` | `2.30x` | `1.09x` | 更慢 |
| Q32 | `2.004s` | `3.677s` | `4.159s` | `2.08x` | `1.13x` | 更慢 |
| Q34 | `5.268s` | `10.947s` | `13.345s` | `2.53x` | `1.22x` | 更慢 |
| Q35 | `6.188s` | `10.897s` | `13.381s` | `2.16x` | `1.23x` | 更慢 |
| Q36 | `1.906s` | `3.047s` | `4.807s` | `2.52x` | `1.58x` | 更慢 |

### 6. 当前稳定使用方式

使用一个已经验证过的 `bolt-cli` 二进制，例如：

```bash
bolt-cli
```

Smoke 命令：

```bash
bolt-cli --format json 'SELECT 1'
bolt-cli --format json --dump_substrait 'SELECT 1'
```

读取本地数据：

```bash
bolt-cli \
  --format json \
  --table data=<data-parquet-path> \
  'SELECT * FROM data LIMIT 5'
```

### 7. 为什么这项工作有意义

这个项目给 Bolt 补上了一个真正面向开发者的入口：

- 做单条查询验证时比 Spark 更快
- 比外部引擎更接近 Bolt 自己的语义
- 可以脚本化，用于 CI 和 LLM 驱动工作流
- 覆盖面已经足够支撑兼容性 campaign，而不只是零散人工验证

在实践里，Bolt CLI 已经变成：

- 一个 SQL 调试器
- 一个兼容性 harness
- 一个 benchmark driver
- 一个可供自动化系统消费的稳定机器接口

### 8. 延伸阅读

- [README](https://github.com/zhangxffff/bolt-cli/blob/stable/20260326-checkpoint/README.md)
- [Current Context](https://github.com/zhangxffff/bolt-cli/blob/stable/20260326-checkpoint/docs/roadmap/current-context.md)
- [Final Stability Checkpoint](https://github.com/zhangxffff/bolt-cli/blob/stable/20260326-checkpoint/docs/roadmap/final-stability-checkpoint-2026-03-26.md)
- [Complete History and Status Archive](https://github.com/zhangxffff/bolt-cli/blob/stable/20260326-checkpoint/docs/roadmap/2026-03-complete-history-and-status.md)
