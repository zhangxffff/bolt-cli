# Testcase Pattern TODO

## Purpose
This document records testcase patterns that are clearly out of scope for the active coverage-first loop.

A pattern belongs here when:
- repeated failures collapse to one stable unsupported reason
- the pattern depends on setup not currently owned by the thin `bolt_sqllogictest` wrapper
- rewrite/lowering still leaves a canonical `bolt` gap that should be handled later

Patterns should be recorded here quickly instead of blocking additional coverage growth.

## Entry Template
### Pattern: `<pattern-id>`
- Status: `todo_optional_gap`
- First recorded:
- Corpus weight:
- Representative files:
- Representative cases:
- Stable failure category:
- Stable diagnostic or reason:
- Why deferred:
- What would unblock it:

## Current Entries
### Pattern: `query:rowsort:group_by_residual.result_mismatch_zero_gain`
- Status: `todo_optional_gap`
- First recorded: `2026-03-25`
- Corpus weight: `328` cases in Round `261`
- Representative files:
  - `group_by.slt`
- Representative cases:
  - remaining rowsort cases extracted from `group_by.slt`
- Stable failure category: `classified_failure`
- Stable diagnostic or reason: `result_mismatch`
- Why deferred:
  - The parser entrypoint is now open for labeled rowsort directives, so this family is fully runnable.
  - Even after that unlock, the entire `group_by.slt` rowsort residual stays at `0` pass and collapses to one stable mismatch family, so it is no longer a growth front.
- What would unblock it:
  - Align rowsort output normalization for grouped rows with upstream sqllogictest expectations before retrying this residual file.

### Pattern: `statement:error:prepare_residual.invalid_json_contract_residual`
- Status: `todo_optional_gap`
- First recorded: `2026-03-25`
- Corpus weight: `1` remaining case in Round `264`
- Representative files:
  - `prepare.slt`
- Representative cases:
  - remaining `statement error` case in `prepare.slt`
- Stable failure category: `unknown_error`
- Stable diagnostic or reason: `invalid_json_contract`
- Why deferred:
  - Round `264` already unlocked `12/13` cases in the residual `prepare` slice.
  - The one leftover case collapses to the same stable contract-family failure and is too small to keep in the active growth loop.
- What would unblock it:
  - Normalize the helper/CLI error payload for this `prepare` residual so the leading JSON contract survives non-zero execution paths.

### Pattern: `statement:ok:bootstrap.expectation_mismatch_zero_gain`
- Status: `todo_optional_gap`
- First recorded: `2026-03-25`
- Corpus weight: `34` cases in Rounds `258-260`
- Representative files:
  - `min_max/list.slt`
  - `min_max/large_list.slt`
  - `string/string.slt`
- Representative cases:
  - statement-only min/max bootstrap cases from `min_max/list.slt`
  - statement-only min/max bootstrap cases from `min_max/large_list.slt`
  - string bootstrap cases from `string/string.slt`
- Stable failure category: `classified_failure`
- Stable diagnostic or reason: `expectation_mismatch`
- Why deferred:
  - The first `statement:ok` bootstrap wave is fully runnable, but every case lands in the same stable expectation-mismatch family.
  - Keeping these three files in the active growth loop would not add any new PASS quickly.
- What would unblock it:
  - Align statement-success rendering and/or fixture normalization with upstream sqllogictest expectations before retrying a larger `statement:ok` campaign.

### Pattern: `query:error:options.result_mismatch`
- Status: `todo_optional_gap`
- First recorded: `2026-03-25`
- Corpus weight: `3` cases in Round `223`
- Representative files:
  - `options.slt`
- Representative cases:
  - `SELECT 1 OPTION max_rows = 1;`
  - remaining `query error` cases in `options.slt`
- Stable failure category: `pass`
- Stable diagnostic or reason: `result_mismatch`
- Why deferred:
  - Round `223` shows the queries execute, but all residuals collapse to stable result-shape/message mismatches rather than parser or planner gaps.
  - Keeping this front in the active loop would not add new PASS quickly.
- What would unblock it:
  - Align error rendering and result normalization for SQL option-related failures with upstream sqllogictest expectations.

### Pattern: `query:error:create_function.result_mismatch`
- Status: `todo_optional_gap`
- First recorded: `2026-03-25`
- Corpus weight: `1` case in Round `226`
- Representative files:
  - `create_function.slt`
- Representative cases:
  - remaining `query error` case in `create_function.slt`
- Stable failure category: `pass`
- Stable diagnostic or reason: `result_mismatch`
- Why deferred:
  - The query executes, but the only residual case is a stable mismatch in rendered error/result semantics.
  - This is too small to keep in the active growth loop.
- What would unblock it:
  - Align result rendering for create-function-related failures with upstream sqllogictest expectations.

### Pattern: `query:error:create_external_table.invalid_json_contract_residual`
- Status: `todo_optional_gap`
- First recorded: `2026-03-25`
- Corpus weight: `1` remaining case in Round `244`
- Representative files:
  - `create_external_table.slt`
- Representative cases:
  - remaining `query error` case in `create_external_table.slt`
- Stable failure category: `unknown_error`
- Stable diagnostic or reason: `invalid_json_contract`
- Why deferred:
  - Round `244` already unlocked one of the two `query error` cases in this file.
  - The remaining case still depends on setup or error-contract behavior outside the thin one-shot runner's high-yield path.
- What would unblock it:
  - Normalize CLI/helper error JSON for external-table setup failures, or add a more explicit setup-aware rewrite for this file family.

### Pattern: `query:error:type_coercion.invalid_json_contract_residual`
- Status: `todo_optional_gap`
- First recorded: `2026-03-25`
- Corpus weight: `5` cases remaining in Round `204`
- Representative files:
  - `type_coercion.slt`
- Representative cases:
  - `SELECT CASE WHEN true THEN [1,2,3] ELSE 'test' END;`
  - remaining `query error` cases in `type_coercion.slt` that still surface non-JSON contract output
- Stable failure category: `unknown_error`
- Stable diagnostic or reason: `invalid_json_contract`
- Why deferred:
  - The runner-side salvage fix in Rounds `202-204` unlocked all `window.slt` and `unnest.slt` query-error cases, but a smaller `type_coercion` residual still fails with the same contract family.
  - The remaining failures no longer justify blocking the main coverage loop.
- What would unblock it:
  - Normalize the remaining planner/runtime non-zero exit paths so the leading JSON error payload reaches the runner without being truncated or displaced.

### Pattern: `spark:array:array_repeat.empty_or_null_literals`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `8` cases in the Round `006` array-repeat slice
- Representative files:
  - `spark/array/array_repeat.slt`
- Representative cases:
  - `SELECT array_repeat('123', 0);`
  - `SELECT array_repeat('123', -1);`
  - `SELECT array_repeat(NULL, 2);`
  - `SELECT array_repeat([NULL], 2);`
  - `SELECT array_repeat('123', CAST(NULL AS INT));`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `Substrait conversion not supported for type case '31'`
- Why deferred:
  - Round `006` already unlocked the non-empty array-repeat cases by normalizing Velox array output.
  - The remaining failures collapse to one converter/runtime family rather than more parser or matcher work.
- What would unblock it:
  - Extend canonical `bolt` handling for the relevant Substrait literal/type shape used by empty and null-bearing array-repeat expressions.

### Pattern: `spark:bitwise_family.typed_shift_vector_casts`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `20` cases in the Round `007` bitwise-family slice
- Representative files:
  - `spark/bitwise/shiftright.slt`
  - `spark/bitwise/shiftrightunsigned.slt`
  - `spark/math/shiftleft.slt`
- Representative cases:
  - `SELECT shiftleft(value, shift) FROM (VALUES (1, 1), (2, 2), (3, 3), (4, 4)) AS t(value, shift);`
  - `SELECT shiftleft(arrow_cast(value, 'Int32'), shift), arrow_typeof(shiftleft(arrow_cast(value, 'Int32'), shift)) FROM VALUES ...`
  - `SELECT shiftright(arrow_cast(value, 'UInt64'), shift), arrow_typeof(shiftright(arrow_cast(value, 'UInt64'), shift)) FROM VALUES ...`
  - `SELECT shiftrightunsigned(arrow_cast(value, 'UInt32'), shift), arrow_typeof(shiftrightunsigned(arrow_cast(value, 'UInt32'), shift)) FROM VALUES ...`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `Parsing for Substrait type not supported`
- Why deferred:
  - Round `007` already unlocked the scalar setup-free bitwise cases at very high yield.
  - The remaining vectorized typed shift cases collapse to a stable canonical `bolt` runtime/type-parsing gap rather than more helper-side planner work.
- What would unblock it:
  - Extend canonical `bolt` Substrait type parsing and execution support for the typed vector shift expressions produced after rewrite.

### Pattern: `spark:bitwise_family.null_shift_typeof_semantics`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `9` cases in the Round `007` bitwise-family slice
- Representative files:
  - `spark/bitwise/shiftright.slt`
  - `spark/bitwise/shiftrightunsigned.slt`
  - `spark/math/shiftleft.slt`
- Representative cases:
  - `SELECT shiftleft(null, 1), arrow_typeof(shiftleft(null, 1));`
  - `SELECT shiftleft(null, null), arrow_typeof(shiftleft(null, null));`
  - `SELECT shiftright(1::bigint, null), arrow_typeof(shiftright(1::bigint, null));`
  - `SELECT shiftrightunsigned(null, 1), arrow_typeof(shiftrightunsigned(null, 1));`
- Stable failure category: `pass`
- Stable diagnostic or reason: `result_mismatch`
- Why deferred:
  - The helper and CLI both execute these queries, but the remaining failures are stable null/type semantics mismatches rather than coverage blockers.
  - Round `007` already captured the high-yield scalar passes without needing to normalize these output semantics immediately.
- What would unblock it:
  - Tighten result normalization or canonical execution semantics for null-producing shift expressions paired with `arrow_typeof(...)`.

### Pattern: `pg_compat:boolean_type_coercion.null_three_valued_logic`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `3` cases in the Round `008` boolean-coercion slice
- Representative files:
  - `pg_compat/pg_compat_type_coercion.slt`
- Representative cases:
  - `select null and null, null or null;`
  - `select true and null, false and null, null and true, null and false;`
  - `select true or null, false or null, null or true, null or false;`
- Stable failure category: `pass`
- Stable diagnostic or reason: `result_mismatch`
- Why deferred:
  - Round `008` already unlocked the non-null boolean coercion cases with no additional helper or runner work.
  - The remaining failures collapse to stable NULL three-valued logic semantics mismatches rather than parser or planner gaps.
- What would unblock it:
  - Align canonical boolean NULL semantics or result normalization for the affected logical operators.

### Pattern: `pg_compat:types.empty_string_rendering`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `3` cases in the Round `009` pg_compat types slice
- Representative files:
  - `pg_compat/pg_compat_types.slt`
- Representative cases:
  - `select 'a'::VARCHAR, ''::VARCHAR`
  - `select 'a'::CHAR, ''::CHAR`
  - `select 'a'::TEXT, ''::TEXT`
- Stable failure category: `pass`
- Stable diagnostic or reason: `result_mismatch`
- Why deferred:
  - Round `009` already unlocked the remaining scalar type-cast cases with no new helper work.
  - The residual failures are stable output-format mismatches around empty-string rendering rather than parser or planning blockers.
- What would unblock it:
  - Normalize empty-string display semantics to match sqllogictest expectations for the pg_compat slice.

### Pattern: `pg_compat:types.special_float_rendering`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `2` cases in the Round `009` pg_compat types slice
- Representative files:
  - `pg_compat/pg_compat_types.slt`
- Representative cases:
  - `select 1.0::FLOAT, 1.023::FLOAT, 'NaN'::FLOAT,'+Inf'::FLOAT,'-Inf'::FLOAT`
  - `select 1.0::REAL, 1.023::REAL, 'NaN'::REAL,'+Inf'::REAL,'-Inf'::REAL`
- Stable failure category: `pass`
- Stable diagnostic or reason: `result_mismatch`
- Why deferred:
  - The current runtime executes these queries successfully, but the residual failures are stable textual formatting mismatches for `NaN` and infinity values.
- What would unblock it:
  - Align float special-value rendering with sqllogictest expectations for the pg_compat slice.

### Pattern: `pg_compat:types.literal_type_gaps`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `4` cases in the Round `009` pg_compat types slice
- Representative files:
  - `pg_compat/pg_compat_types.slt`
- Representative cases:
  - `select 1.0::DECIMAL(5,3) as one, 2.023::DECIMAL(5,3) as two, 3.023::DECIMAL(5,2) as three`
  - `select '2018-01-01'::DATE`
  - `select '12:00:01'::TIME`
  - `select '2018-01-01 12:00:00'::TIMESTAMP`
- Stable failure category: `runtime_error` / `pass`
- Stable diagnostic or reason: `Substrait conversion not supported for type case '24'`, `type case '34'`, `type case '37'`, and date-literal rendering mismatch
- Why deferred:
  - Round `009` already captured the high-yield integer, unsigned, boolean, and most scalar cast cases.
  - The remaining failures collapse to canonical literal-type conversion or rendering gaps, not runner coverage blockers.
- What would unblock it:
  - Extend canonical literal type support and date/time/timestamp rendering for the affected Substrait literal shapes.

### Pattern: `spark:array:array_contains.ddl_setup_gap`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `3` cases in the Round `019` array_contains slice
- Representative files:
  - `spark/array/array_contains.slt`
- Representative cases:
  - `CREATE TABLE test_arrays AS VALUES ...`
  - `SELECT column1, array_contains(column2, column3), array_contains(column2, 10) FROM test_arrays ORDER BY column1;`
  - `DROP TABLE test_arrays;`
- Stable failure category: `protocol_error` / `unknown_error`
- Stable diagnostic or reason: `invalid_json_contract` caused by one-shot CLI execution with no persistent DDL/catalog state
- Why deferred:
  - Round `019` already unlocks the high-yield scalar and nested-array cases without widening the runner or CLI contract.
  - The remaining failures depend on multi-statement table lifecycle support, which is outside the current one-shot coverage-first loop.
- What would unblock it:
  - Add explicit multi-statement or persistent session support to `bolt-cli`, or model the setup via repo-local fixture rewriting.

### Pattern: `spark:array:array_contains.null_semantics`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `3` cases in the Round `019` array_contains slice
- Representative files:
  - `spark/array/array_contains.slt`
- Representative cases:
  - `SELECT array_contains(array(1, NULL, 3), 2);`
  - `SELECT array_contains(array(NULL, NULL), 1);`
  - `SELECT array_contains(array('a', NULL, 'c'), 'd');`
- Stable failure category: `pass`
- Stable diagnostic or reason: `result_mismatch`
- Why deferred:
  - The planner and runtime execute these queries successfully, but the residual failures collapse to stable null-propagation semantics rather than coverage blockers.
  - Round `019` already captures the majority of scalar and nested-array cases.
- What would unblock it:
  - Align `array_contains` null semantics or result normalization with the upstream Spark/DataFusion expectations.

### Pattern: `spark:array:array.unknown_type_extension_literals`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `3` cases in the Round `020` array slice
- Representative files:
  - `spark/array/array.slt`
- Representative cases:
  - `SELECT array();`
  - `SELECT array(), array(array());`
  - `SELECT array(null);`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `The type extension only have unknown type.`
- Why deferred:
  - Round `020` already captures the majority of array literal construction cases with no runner changes.
  - The residual failures collapse to canonical type-extension handling for empty or null-only array literals.
- What would unblock it:
  - Extend canonical Substrait array-literal handling for unknown/empty element types in `bolt`, or lower those literals in the rewrite layer before execution.

### Pattern: `spark:array:array.rendering_semantics`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `2` cases in the Round `020` array slice
- Representative files:
  - `spark/array/array.slt`
- Representative cases:
  - `SELECT array['hello', '', null, 'nULl', 'nULlx', 'aa\"bb', 'mm\\nn', 'uu,vv', 'yy zz'];`
  - `SELECT array(arrow_cast(array(1), 'LargeList(Int64)'), arrow_cast(array(), 'LargeList(Int64)'));`
- Stable failure category: `pass`
- Stable diagnostic or reason: `result_mismatch`
- Why deferred:
  - The planner and runtime execute these queries, but the remaining failures are stable textual rendering mismatches for nested/escaped array output.
- What would unblock it:
  - Tighten result normalization for nested arrays and escaped string rendering in the sqllogictest comparison layer.

### Pattern: `spark:hash:sha2.typed_argument_type_parsing`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `8` cases in the Round `022` sha2 slice
- Representative files:
  - `spark/hash/sha2.slt`
- Representative cases:
  - `SELECT sha2(expr, 256::INT) FROM VALUES ('foo'), ('bar') AS t(expr);`
  - `SELECT sha2('foo', bit_length) FROM VALUES (0::INT), (256::INT), (224::INT), (384::INT), (512::INT), (128::INT) AS t(bit_length);`
  - `SELECT sha2(expr, bit_length) FROM VALUES ('foo',0::INT), ('bar',224::INT), ('baz',384::INT), ('qux',512::INT), ('qux',128::INT) AS t(expr, bit_length);`
  - `SELECT sha2(arrow_cast('foo', 'Utf8'), bit_length) FROM VALUES (224::INT), (256::INT) AS t(bit_length);`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `Parsing for Substrait type not supported`
- Why deferred:
  - Round `022` already unlocks the scalar constant `sha2` cases without changing the mainline runner or helper contract.
  - The remaining failures collapse to canonical `bolt` Substrait type parsing for column-driven and typed-string argument shapes.
- What would unblock it:
  - Extend canonical `bolt` Substrait type parsing support for the typed argument shapes emitted after rewrite, or add a rewrite-layer lowering that normalizes those argument types before execution.

### Pattern: `spark:hash:sha2.binary_arrow_cast_literals`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `3` cases in the Round `022` sha2 slice
- Representative files:
  - `spark/hash/sha2.slt`
- Representative cases:
  - `SELECT sha2(arrow_cast('foo', 'Binary'), bit_length) FROM VALUES (224::INT), (256::INT) AS t(bit_length);`
  - `SELECT sha2(arrow_cast('foo', 'LargeBinary'), bit_length) FROM VALUES (224::INT), (256::INT) AS t(bit_length);`
  - `SELECT sha2(arrow_cast('foo', 'BinaryView'), bit_length) FROM VALUES (224::INT), (256::INT) AS t(bit_length);`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `Substrait conversion not supported for type case '13'`
- Why deferred:
  - The planner and runner both execute the setup-free sha2 slice, but the binary `arrow_cast` cases collapse to one canonical literal/type conversion gap.
  - Round `022` already captures the highest-yield constant-string `sha2` coverage without widening the core rewrite scope.
- What would unblock it:
  - Extend canonical `bolt` handling for the affected binary literal/type shape, or teach the rewrite layer to normalize those binary casts into a supported canonical representation.

### Pattern: `spark:hash:sha2.null_unknown_type_extensions`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `2` cases in the Round `022` sha2 slice
- Representative files:
  - `spark/hash/sha2.slt`
- Representative cases:
  - `select sha2(null, 0);`
  - `select sha2('a', null);`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `The type extension only have unknown type.`
- Why deferred:
  - The residual failures collapse to null-only extension typing, not to runner parsing or fixture coverage issues.
  - Round `022` already unlocks the scalar non-null sha2 cases with no mainline contract change.
- What would unblock it:
  - Add rewrite-layer lowering or canonical execution support for null-only `sha2` argument extensions.

### Pattern: `spark:datetime:date_arithmetic.result_semantics`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `16` cases in the Round `024` date-arithmetic slice
- Representative files:
  - `spark/datetime/date_add.slt`
  - `spark/datetime/date_sub.slt`
  - `spark/datetime/dateadd.slt`
- Representative cases:
  - `SELECT date_add('2016-07-30'::date, 1::int);`
  - `SELECT date_sub('2016-07-30'::date, 1::int);`
  - `SELECT dateadd('2016-07-30'::date, 1::int);`
  - `SELECT date_sub('2016-07-30'::date, -5::int);`
- Stable failure category: `pass`
- Stable diagnostic or reason: `result_mismatch`
- Why deferred:
  - Round `024` already captures the entire setup-free date-arithmetic family and yields a strong coverage increase without widening the runner contract.
  - The residual failures collapse to one stable output/semantic mismatch family rather than parser, planner, or canonical runtime coverage blockers.
- What would unblock it:
  - Align `date_add` / `date_sub` / `dateadd` result semantics or sqllogictest date normalization with the upstream DataFusion expectations.

### Pattern: `spark:string:char.column_argument_type_parsing`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `1` case in the Round `025` small string scalar slice
- Representative files:
  - `spark/string/char.slt`
- Representative cases:
  - `SELECT char(a) FROM (VALUES (-1::INT), (0::INT), (65::INT), (321::INT)) AS t(a);`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `Parsing for Substrait type not supported`
- Why deferred:
  - Round `025` already unlocks the rest of the small string scalar family with no runner changes.
  - The only remaining failure collapses to a canonical typed-column parsing gap, not to additional coverage work in the loop harness.
- What would unblock it:
  - Extend canonical `bolt` Substrait type parsing for the column-driven `char(...)` argument shape, or normalize that shape in the rewrite layer before execution.

### Pattern: `spark:math:expm1.column_argument_type_parsing`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `1` case in the Round `027` expm1 slice
- Representative files:
  - `spark/math/expm1.slt`
- Representative cases:
  - `SELECT expm1(a) FROM (VALUES (0::INT), (1::INT)) AS t(a);`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `Parsing for Substrait type not supported`
- Why deferred:
  - Round `027` already unlocks the constant-argument `expm1` cases with no runner changes.
  - The only remaining failure collapses to a canonical typed-column parsing gap, not to more loop-side coverage work.
- What would unblock it:
  - Extend canonical `bolt` Substrait type parsing for column-driven `expm1(...)` argument shapes, or normalize them in the rewrite layer before execution.

### Pattern: `spark:bitmap:bitmap_count.binary_literal_type_shapes`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `8` cases in the Round `028` bitmap_count slice
- Representative files:
  - `spark/bitmap/bitmap_count.slt`
- Representative cases:
  - `SELECT bitmap_count(a) FROM (VALUES (X'0AB0'), (X'0AB0CD'), (NULL)) AS t(a);`
  - `SELECT bitmap_count(arrow_cast(a, 'LargeBinary')) FROM (VALUES (X'0AB0'), (X'0AB0CD'), (NULL)) AS t(a);`
  - `SELECT bitmap_count(arrow_cast(a, 'FixedSizeBinary(2)')) FROM (VALUES (X'1010'), (X'0AB0'), (X'FFFF'), (NULL)) AS t(a);`
  - `SELECT bitmap_count(arrow_cast(a, 'Dictionary(Int64, Binary)')) FROM (VALUES (X'1010'), (X'0AB0'), (X'FFFF'), (NULL)) AS t(a);`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `Substrait conversion not supported for type case '13'`
- Why deferred:
  - Round `028` already unlocks the direct scalar `bitmap_count` cases without widening the runner or rewrite contract.
  - The residual failures collapse to one canonical binary-literal/type-shape family, not to more loop-side parsing work.
- What would unblock it:
  - Extend canonical `bolt` support for the affected binary literal/type shapes, or normalize them in the rewrite layer before execution.

### Pattern: `spark:math:sec.column_argument_type_parsing`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `2` cases in the Round `029` sec slice
- Representative files:
  - `spark/math/sec.slt`
- Representative cases:
  - `SELECT sec(a) FROM (VALUES (0::INT), (1::INT), (-1::INT), (null)) AS t(a);`
  - `SELECT sec(a) FROM (VALUES (pi()), (3 * pi()/2), (pi()/2) , (arrow_cast('NAN','Float32'))) AS t(a);`
- Stable failure category: `runtime_error`
- Stable diagnostic or reason: `Parsing for Substrait type not supported`
- Why deferred:
  - Round `029` already unlocks the constant-argument `sec(...)` case without widening the runner or rewrite contract.
  - The residual failures collapse to a stable canonical typed-column parsing gap, not to more loop-side coverage work.
- What would unblock it:
  - Extend canonical `bolt` Substrait type parsing for column-driven `sec(...)` argument shapes, or normalize those shapes in the rewrite layer before execution.

### Pattern: `spark:aggregate:avg.unsupported_rel.aggregate`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `6` cases in the Round `030` avg slice
- Representative files:
  - `spark/aggregate/avg.slt`
- Representative cases:
  - `SELECT avg(a) FROM (VALUES (10::INT), (20::INT), (30::INT), (40::INT), (50::INT)) AS t(a);`
  - `SELECT avg(a) FROM (VALUES (40::INT), (23::INT), (17::INT), (40::INT), (NULL)) AS t(a);`
  - `SELECT a % 2 AS g, avg(a) FROM (VALUES (40), (23), (17), (40), (30)) AS t(a) GROUP BY g ORDER BY g;`
  - `SELECT a, avg(a) FROM (VALUES (0::INT), (0::INT)) AS t(a) GROUP BY a ORDER BY a;`
- Stable failure category: `compatibility_gap`
- Stable diagnostic or reason: `Substrait plan is not yet supported by the Stage 02 bolt-cli runtime.`
- Why deferred:
  - Round `030` was intentionally used as the first zero-gain confirmation round after the positive `query:basic` fronts were exhausted.
  - All cases collapse to the same aggregate compatibility gate, so keeping this family in the active loop would no longer grow pass coverage.
- What would unblock it:
  - Add aggregate rewrite/lowering support in `bolt-cli`, and only then evaluate whether any residual canonical aggregate gaps must be addressed in optional follow-up work.

### Pattern: `query:rowsort:order.invalid_json_contract`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `152` cases in the Round `044` order slice
- Representative files:
  - `order.slt`
- Representative cases:
  - `SELECT 1 AS id UNION ALL SELECT 2 AS id ORDER BY id;`
  - `SELECT c1, c2 FROM (VALUES (1, 'a'), (2, 'b')) AS t(c1, c2) ORDER BY c2;`
- Stable failure category: `protocol_error`
- Stable diagnostic or reason: `invalid_json_contract` (with a residual `result_mismatch` tail)
- Why deferred:
  - Rounds `031-043` already exhausted every positive `query:rowsort` front exposed by the initial rowsort probe.
  - Round `044` was used as the post-growth confirmation round, and every case in `order.slt` collapsed to one stable contract/mismatch family without adding any new pass coverage.
- What would unblock it:
  - Improve query result contract handling for the `order.slt` family, then reevaluate the remaining row-comparison mismatches after the invalid JSON contract failures are gone.

### Pattern: `query:error:aggregate.invalid_json_contract`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `35` cases in the Round `068` aggregate query:error slice
- Representative files:
  - `aggregate.slt`
- Representative cases:
  - `SELECT avg(c1) FROM (VALUES (1), (2), (3)) AS t(c1);`
  - `SELECT min(c1), max(c1) FROM (VALUES (1), (2), (3)) AS t(c1);`
  - `SELECT count(*) FROM (VALUES (1), (2), (3)) AS t(c1);`
- Stable failure category: `protocol_error`
- Stable diagnostic or reason: `invalid_json_contract`
- Why deferred:
  - Round `068` was used as the first zero-gain confirmation round after the positive `query:error` fronts were exhausted.
  - All `35` extracted cases collapse to the same stable invalid JSON contract family, so keeping this aggregate slice in the active fast-growth loop would no longer add passing coverage.
- What would unblock it:
  - Stabilize the aggregate error-path JSON contract emitted through the `bolt-cli` runner/helper boundary, then reevaluate whether any remaining aggregate cases should move to the rewrite or canonical optional queues.

### Pattern: `statement:error:aggregate.invalid_json_contract`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `38` cases in the Round `079` aggregate statement:error slice
- Representative files:
  - `aggregate.slt`
- Representative cases:
  - `SELECT avg(c1) FROM (VALUES (1), (2), (3)) AS t(c1);`
  - `SELECT min(c1), max(c1) FROM (VALUES (1), (2), (3)) AS t(c1);`
  - `SELECT count(*) FROM (VALUES (1), (2), (3)) AS t(c1);`
- Stable failure category: `protocol_error`
- Stable diagnostic or reason: `invalid_json_contract`
- Why deferred:
  - Rounds `069-078` exhausted every positive `statement:error` front exposed by the initial extracted-file probe.
  - Round `079` was used as the first zero-gain confirmation round for the `statement:error` campaign, and all `38` cases collapse to the same invalid JSON contract family without adding any new passing coverage.
- What would unblock it:
  - Stabilize the aggregate error-path JSON contract for statement execution through the `bolt-cli` runner/helper boundary, then reevaluate whether any residual aggregate statement-error cases need rewrite or canonical follow-up work.

### Pattern: `query:basic:aggregate.zero_gain`
- Status: `todo_optional_gap`
- First recorded: `2026-03-24`
- Corpus weight: `701` cases in the Round `090` aggregate query:basic slice
- Representative files:
  - `aggregate.slt`
- Representative cases:
  - `SELECT avg(c1) FROM (VALUES (1), (2), (3)) AS t(c1);`
  - `SELECT min(c1), max(c1) FROM (VALUES (1), (2), (3)) AS t(c1);`
  - `SELECT count(*) FROM (VALUES (1), (2), (3)) AS t(c1);`
  - `SELECT c1 % 2, avg(c1) FROM (VALUES (1), (2), (3), (4)) AS t(c1) GROUP BY c1 % 2 ORDER BY 1;`
- Stable failure category: `mixed_optional_gap`
- Stable diagnostic or reason: `invalid_json_contract` dominant with `result_mismatch` tail
- Why deferred:
  - Rounds `080-089` exhausted the highest-yield positive query:basic fronts exposed by the extracted-file rescan.
  - Round `090` was used as the new zero-gain confirmation round, and all `701` aggregate cases remained failing without adding any new pass coverage.
- What would unblock it:
  - Stabilize aggregate result/error handling for the `bolt-cli` query contract, then split the remaining failures into rewrite-driven aggregate lowering versus canonical post-rewrite optional gaps.

### Pattern: `statement:error:create_function_residual.invalid_json_contract_residual`
- Status: `todo_optional_gap`
- First recorded: `2026-03-25`
- Corpus weight: `1` residual case in the Round `275` create_function statement:error slice
- Representative files:
  - `create_function.slt`
- Representative cases:
  - `CREATE FUNCTION answer() RETURNS INT RETURN SELECT 42;`
- Stable failure category: `protocol_error`
- Stable diagnostic or reason: `invalid_json_contract`
- Why deferred:
  - Round `275` still produced positive coverage, but one residual case remained pinned to the same invalid JSON contract family.
  - Keeping this single residual in the active fast-growth loop would not materially improve coverage growth compared with harvesting the remaining higher-yield `statement:error` fronts.
- What would unblock it:
  - Stabilize the helper/runner error-path JSON contract for DDL-style statement errors, then reevaluate the remaining `create_function` residual case.

### Pattern: `statement:error:ddl_residual.invalid_json_contract_residual`
- Status: `todo_optional_gap`
- First recorded: `2026-03-25`
- Corpus weight: `7` residual cases in the Round `286` ddl statement:error slice
- Representative files:
  - `ddl.slt`
- Representative cases:
  - `DROP TABLE missing_table;`
  - `ALTER TABLE missing_table ADD COLUMN c1 INT;`
- Stable failure category: `protocol_error`
- Stable diagnostic or reason: `invalid_json_contract`
- Why deferred:
  - Round `286` still produced large positive coverage, but the remaining failures collapsed into one stable contract family.
  - Keeping these residuals in the active loop is lower value than harvesting the remaining untouched statement:error fronts.
- What would unblock it:
  - Stabilize helper/runner error-path JSON handling for DDL statement failures, then reevaluate the remaining ddl residuals.

### Pattern: `statement:error:create_external_table_residual.invalid_json_contract_residual`
- Status: `todo_optional_gap`
- First recorded: `2026-03-25`
- Corpus weight: `2` residual cases in the Round `287` create_external_table statement:error slice
- Representative files:
  - `create_external_table.slt`
- Representative cases:
  - `CREATE EXTERNAL TABLE missing_csv STORED AS CSV LOCATION '/tmp/missing.csv';`
  - `CREATE EXTERNAL TABLE bad_schema STORED AS PARQUET LOCATION '/tmp/missing.parquet';`
- Stable failure category: `protocol_error`
- Stable diagnostic or reason: `invalid_json_contract`
- Why deferred:
  - Round `287` produced strong positive coverage, but the last two failures stabilized into the same contract family.
  - These residuals are now lower priority than the untouched statement:error files that can still add new passes.
- What would unblock it:
  - Stabilize helper/runner error-path JSON handling for external-table statement failures, then reevaluate the remaining residuals.
