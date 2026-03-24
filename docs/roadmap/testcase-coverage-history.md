# Testcase Coverage History

## Purpose
This document is append-only. Every coverage-first round must record the testcase counts achieved in that round so later reviews can answer:
- which round unlocked which pattern
- how quickly runnable coverage grew
- when a pattern was moved to TODO instead of being kept in the active loop

## Round Template
Use this template for every new round:

### Round `NNN`
- Date:
- Target patterns:
- Corpus scope:
- Sample cases:
- Broad cases:
- Runnable cases:
- Passed cases:
- New passes this round:
- Failed cases:
- Classified failures:
- Skipped cases:
- New supported patterns:
- New TODO patterns:
- Top failure reasons:
- Related commit:
- Artifacts:

## Baseline
- No coverage-first rounds recorded yet.
- Start recording from the first upstream-pattern round, not from the earlier handcrafted smoke-only milestones.

### Round `001`
- Date: `2026-03-24`
- Target patterns: `query:basic`
- Corpus scope: upstream-derived DataFusion sqllogictest `query:basic` slice from [query:basic.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.json)
- Sample cases: `20`
- Broad cases: `60`
- Runnable cases: `5`
- Passed cases: `3`
- New passes this round: `3`
- Failed cases: `57`
- Classified failures: `57`
- Skipped cases: `0`
- New supported patterns: `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `invalid_json_contract (55)`, `result_mismatch (2)`
- Related commit: `feat: coverage round 001 support query:basic (+3 pass, +5 runnable)`
- Artifacts:
  - `.artifacts/coverage/001/summary.json`
  - `.artifacts/coverage/001/sample-report.json`
  - `.artifacts/coverage/001/broad-report.json`

### Round `002`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:string:substring`
- Corpus scope: upstream-derived substring slice from [query:basic.substring.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.substring.json)
- Sample cases: `10`
- Broad cases: `22`
- Runnable cases: `22`
- Passed cases: `15`
- New passes this round: `12`
- Failed cases: `7`
- Classified failures: `7`
- Skipped cases: `0`
- New supported patterns: `spark:string:substring` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `result_mismatch (7)`
- Related commit: `feat: coverage round 002 support query:basic (+12 pass, +17 runnable)`
- Artifacts:
  - `.artifacts/coverage/002/summary.json`
  - `.artifacts/coverage/002/sample-report.json`
  - `.artifacts/coverage/002/broad-report.json`

### Round `003`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:string:length_family`
- Corpus scope: upstream-derived string length-family slice from [query:basic.length_family.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.length_family.json)
- Sample cases: `8`
- Broad cases: `8`
- Runnable cases: `8`
- Passed cases: `8`
- New passes this round: `8`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:string:length_family` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 003 support query:basic (+8 pass, +8 runnable)`
- Global snapshot: `.artifacts/coverage/snapshots/003/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/003/summary.json`
  - `.artifacts/coverage/003/sample-report.json`
  - `.artifacts/coverage/003/broad-report.json`

### Round `004`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:string:concat`
- Corpus scope: upstream-derived concat slice from [query:basic.concat.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.concat.json)
- Sample cases: `10`
- Broad cases: `10`
- Runnable cases: `10`
- Passed cases: `6`
- New passes this round: `6`
- Failed cases: `4`
- Classified failures: `4`
- Skipped cases: `0`
- New supported patterns: `spark:string:concat` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `result_mismatch (3)`, `invalid_json_contract (1)`
- Related commit: `feat: coverage round 004 support query:basic (+6 pass, +10 runnable)`
- Artifacts:
  - `.artifacts/coverage/004/summary.json`
  - `.artifacts/coverage/004/sample-report.json`
  - `.artifacts/coverage/004/broad-report.json`

### Round `005`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:string:ascii`
- Corpus scope: upstream-derived ascii slice from [query:basic.ascii.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.ascii.json)
- Sample cases: `6`
- Broad cases: `6`
- Runnable cases: `6`
- Passed cases: `4`
- New passes this round: `4`
- Failed cases: `2`
- Classified failures: `2`
- Skipped cases: `0`
- New supported patterns: `spark:string:ascii` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `invalid_json_contract (1)`, `result_mismatch (1)`
- Related commit: `feat: coverage round 005 support query:basic (+4 pass, +6 runnable)`
- Artifacts:
  - `.artifacts/coverage/005/summary.json`
  - `.artifacts/coverage/005/sample-report.json`
  - `.artifacts/coverage/005/broad-report.json`

### Round `006`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:array:array_repeat`
- Corpus scope: upstream-derived array-repeat slice from [query:basic.array_repeat.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.array_repeat.json)
- Sample cases: `14`
- Broad cases: `14`
- Runnable cases: `14`
- Passed cases: `6`
- New passes this round: `6`
- Failed cases: `8`
- Classified failures: `8`
- Skipped cases: `0`
- New supported patterns: `spark:array:array_repeat` within `query:basic`
- New TODO patterns: `spark:array:array_repeat.empty_or_null_literals`
- Top failure reasons: `result_mismatch (8)`
- Related commit: `feat: coverage round 006 support query:basic (+6 pass, +14 runnable)`
- Global snapshot: `.artifacts/coverage/snapshots/006/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/006/summary.json`
  - `.artifacts/coverage/006/sample-report.json`
  - `.artifacts/coverage/006/broad-report.json`

### Round `007`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:bitwise_family`
- Corpus scope: upstream-derived bitwise-family slice from [query:basic.spark:bitwise_family.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.spark:bitwise_family.json)
- Sample cases: `20`
- Broad cases: `172`
- Runnable cases: `172`
- Passed cases: `143`
- New passes this round: `143`
- Failed cases: `29`
- Classified failures: `29`
- Skipped cases: `0`
- New supported patterns: `spark:bitwise_family` within `query:basic`
- New TODO patterns: `spark:bitwise_family.typed_shift_vector_casts`, `spark:bitwise_family.null_shift_typeof_semantics`
- Top failure reasons: `result_mismatch (29)`
- Related commit: `feat: coverage round 007 support query:basic (+143 pass, +172 runnable)`
- Artifacts:
  - `.artifacts/coverage/007/summary.json`
  - `.artifacts/coverage/007/sample-report.json`
  - `.artifacts/coverage/007/broad-report.json`

### Round `008`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `pg_compat:boolean_type_coercion`
- Corpus scope: upstream-derived boolean-coercion slice from [query:basic.pg_compat_boolean_type_coercion.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.pg_compat_boolean_type_coercion.json)
- Sample cases: `5`
- Broad cases: `7`
- Runnable cases: `7`
- Passed cases: `4`
- New passes this round: `4`
- Failed cases: `3`
- Classified failures: `3`
- Skipped cases: `0`
- New supported patterns: `pg_compat:boolean_type_coercion` within `query:basic`
- New TODO patterns: `pg_compat:boolean_type_coercion.null_three_valued_logic`
- Top failure reasons: `result_mismatch (3)`
- Related commit: `feat: coverage round 008 support query:basic (+4 pass, +7 runnable)`
- Artifacts:
  - `.artifacts/coverage/008/summary.json`
  - `.artifacts/coverage/008/sample-report.json`
  - `.artifacts/coverage/008/broad-report.json`

### Round `009`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `pg_compat:types`
- Corpus scope: upstream-derived pg_compat types slice from [query:basic.pg_compat_types.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.pg_compat_types.json)
- Sample cases: `10`
- Broad cases: `20`
- Runnable cases: `20`
- Passed cases: `11`
- New passes this round: `11`
- Failed cases: `9`
- Classified failures: `9`
- Skipped cases: `0`
- New supported patterns: `pg_compat:types` within `query:basic`
- New TODO patterns: `pg_compat:types.empty_string_rendering`, `pg_compat:types.special_float_rendering`, `pg_compat:types.literal_type_gaps`
- Top failure reasons: `result_mismatch (9)`
- Related commit: `feat: coverage round 009 support query:basic (+11 pass, +20 runnable)`
- Global snapshot: `.artifacts/coverage/snapshots/009/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/009/summary.json`
  - `.artifacts/coverage/009/sample-report.json`
  - `.artifacts/coverage/009/broad-report.json`

### Round `010`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:math:rint`
- Corpus scope: upstream-derived rint slice from [query:basic.rint.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.rint.json)
- Sample cases: `10`
- Broad cases: `18`
- Runnable cases: `18`
- Passed cases: `18`
- New passes this round: `18`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:math:rint` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 010 support query:basic (+18 pass, +18 runnable)`
- Artifacts:
  - `.artifacts/coverage/010/summary.json`
  - `.artifacts/coverage/010/sample-report.json`
  - `.artifacts/coverage/010/broad-report.json`

### Round `011`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:math:width_bucket`
- Corpus scope: upstream-derived width-bucket slice from [query:basic.width_bucket.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.width_bucket.json)
- Sample cases: `10`
- Broad cases: `17`
- Runnable cases: `17`
- Passed cases: `17`
- New passes this round: `17`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:math:width_bucket` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 011 support query:basic (+17 pass, +17 runnable)`
- Artifacts:
  - `.artifacts/coverage/011/summary.json`
  - `.artifacts/coverage/011/sample-report.json`
  - `.artifacts/coverage/011/broad-report.json`

### Round `012`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:hash:crc32`
- Corpus scope: upstream-derived crc32 slice from [query:basic.crc32.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.crc32.json)
- Sample cases: `10`
- Broad cases: `12`
- Runnable cases: `12`
- Passed cases: `12`
- New passes this round: `12`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:hash:crc32` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 012 support query:basic (+12 pass, +12 runnable)`
- Global snapshot: `.artifacts/coverage/snapshots/012/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/012/summary.json`
  - `.artifacts/coverage/012/sample-report.json`
  - `.artifacts/coverage/012/broad-report.json`

### Round `013`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:predicate:like`
- Corpus scope: upstream-derived like slice from [query:basic.like.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.like.json)
- Sample cases: `10`
- Broad cases: `12`
- Runnable cases: `12`
- Passed cases: `12`
- New passes this round: `12`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:predicate:like` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 013 support query:basic (+12 pass, +12 runnable)`
- Artifacts:
  - `.artifacts/coverage/013/summary.json`
  - `.artifacts/coverage/013/sample-report.json`
  - `.artifacts/coverage/013/broad-report.json`

### Round `014`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:hash:sha1`
- Corpus scope: upstream-derived sha1 slice from [query:basic.sha1.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.sha1.json)
- Sample cases: `10`
- Broad cases: `11`
- Runnable cases: `11`
- Passed cases: `11`
- New passes this round: `11`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:hash:sha1` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 014 support query:basic (+11 pass, +11 runnable)`
- Artifacts:
  - `.artifacts/coverage/014/summary.json`
  - `.artifacts/coverage/014/sample-report.json`
  - `.artifacts/coverage/014/broad-report.json`

### Round `015`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:predicate:ilike`
- Corpus scope: upstream-derived ilike slice from [query:basic.ilike.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.ilike.json)
- Sample cases: `10`
- Broad cases: `10`
- Runnable cases: `10`
- Passed cases: `10`
- New passes this round: `10`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:predicate:ilike` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 015 support query:basic (+10 pass, +10 runnable)`
- Global snapshot: `.artifacts/coverage/snapshots/015/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/015/summary.json`
  - `.artifacts/coverage/015/sample-report.json`
  - `.artifacts/coverage/015/broad-report.json`

### Round `016`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:url:try_url_decode`
- Corpus scope: upstream-derived try_url_decode slice from [query:basic.try_url_decode.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.try_url_decode.json)
- Sample cases: `9`
- Broad cases: `9`
- Runnable cases: `9`
- Passed cases: `9`
- New passes this round: `9`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:url:try_url_decode` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 016 support query:basic (+9 pass, +9 runnable)`
- Artifacts:
  - `.artifacts/coverage/016/summary.json`
  - `.artifacts/coverage/016/sample-report.json`
  - `.artifacts/coverage/016/broad-report.json`

### Round `017`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:hash:sha`
- Corpus scope: upstream-derived sha slice from [query:basic.sha.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.sha.json)
- Sample cases: `8`
- Broad cases: `8`
- Runnable cases: `8`
- Passed cases: `8`
- New passes this round: `8`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:hash:sha` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 017 support query:basic (+8 pass, +8 runnable)`
- Artifacts:
  - `.artifacts/coverage/017/summary.json`
  - `.artifacts/coverage/017/sample-report.json`
  - `.artifacts/coverage/017/broad-report.json`

### Round `018`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:string:elt`
- Corpus scope: upstream-derived elt slice from [query:basic.elt.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.elt.json)
- Sample cases: `7`
- Broad cases: `7`
- Runnable cases: `7`
- Passed cases: `7`
- New passes this round: `7`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:string:elt` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 018 support query:basic (+7 pass, +7 runnable)`
- Global snapshot: `.artifacts/coverage/snapshots/018/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/018/summary.json`
  - `.artifacts/coverage/018/sample-report.json`
  - `.artifacts/coverage/018/broad-report.json`

### Round `019`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:array:array_contains`
- Corpus scope: upstream-derived array_contains slice from [query:basic.array_contains.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.array_contains.json)
- Sample cases: `10`
- Broad cases: `17`
- Runnable cases: `17`
- Passed cases: `11`
- New passes this round: `11`
- Failed cases: `6`
- Classified failures: `6`
- Skipped cases: `0`
- New supported patterns: `spark:array:array_contains` within `query:basic`
- New TODO patterns: `spark:array:array_contains.ddl_setup_gap`, `spark:array:array_contains.null_semantics`
- Top failure reasons: `result_mismatch (3)`, `invalid_json_contract (3)`
- Related commit: `feat: coverage round 019 support query:basic (+11 pass, +17 runnable)`
- Artifacts:
  - `.artifacts/coverage/019/summary.json`
  - `.artifacts/coverage/019/sample-report.json`
  - `.artifacts/coverage/019/broad-report.json`

### Round `020`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:array:array`
- Corpus scope: upstream-derived array slice from [query:basic.array.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.array.json)
- Sample cases: `10`
- Broad cases: `13`
- Runnable cases: `13`
- Passed cases: `8`
- New passes this round: `8`
- Failed cases: `5`
- Classified failures: `5`
- Skipped cases: `0`
- New supported patterns: `spark:array:array` within `query:basic`
- New TODO patterns: `spark:array:array.unknown_type_extension_literals`, `spark:array:array.rendering_semantics`
- Top failure reasons: `result_mismatch (5)`
- Related commit: `feat: coverage round 020 support query:basic (+8 pass, +13 runnable)`
- Artifacts:
  - `.artifacts/coverage/020/summary.json`
  - `.artifacts/coverage/020/sample-report.json`
  - `.artifacts/coverage/020/broad-report.json`

### Round `021`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:string:space`
- Corpus scope: upstream-derived space slice from [query:basic.space.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.space.json)
- Sample cases: `5`
- Broad cases: `5`
- Runnable cases: `5`
- Passed cases: `5`
- New passes this round: `5`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:string:space` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 021 support query:basic (+5 pass, +5 runnable)`
- Global snapshot: `.artifacts/coverage/snapshots/021/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/021/summary.json`
  - `.artifacts/coverage/021/sample-report.json`
  - `.artifacts/coverage/021/broad-report.json`

### Round `022`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:hash:sha2`
- Corpus scope: upstream-derived sha2 slice from [query:basic.sha2.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.sha2.json)
- Sample cases: `10`
- Broad cases: `19`
- Runnable cases: `19`
- Passed cases: `6`
- New passes this round: `6`
- Failed cases: `13`
- Classified failures: `13`
- Skipped cases: `0`
- New supported patterns: `spark:hash:sha2` within `query:basic`
- New TODO patterns: `spark:hash:sha2.typed_argument_type_parsing`, `spark:hash:sha2.binary_arrow_cast_literals`, `spark:hash:sha2.null_unknown_type_extensions`
- Top failure reasons: `result_mismatch (13)`
- Related commit: `feat: coverage round 022 support query:basic (+6 pass, +19 runnable)`
- Artifacts:
  - `.artifacts/coverage/022/summary.json`
  - `.artifacts/coverage/022/sample-report.json`
  - `.artifacts/coverage/022/broad-report.json`

### Round `023`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:datetime:clock_extractors`
- Corpus scope: upstream-derived datetime clock extractor slice from [query:basic.datetime_clock_extractors.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.datetime_clock_extractors.json)
- Sample cases: `10`
- Broad cases: `12`
- Runnable cases: `12`
- Passed cases: `12`
- New passes this round: `12`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:datetime:clock_extractors` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 023 support query:basic (+12 pass, +12 runnable)`
- Artifacts:
  - `.artifacts/coverage/023/summary.json`
  - `.artifacts/coverage/023/sample-report.json`
  - `.artifacts/coverage/023/broad-report.json`

### Round `024`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:datetime:date_arithmetic`
- Corpus scope: upstream-derived date arithmetic slice from [query:basic.datetime_date_arithmetic.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.datetime_date_arithmetic.json)
- Sample cases: `12`
- Broad cases: `28`
- Runnable cases: `28`
- Passed cases: `12`
- New passes this round: `12`
- Failed cases: `16`
- Classified failures: `16`
- Skipped cases: `0`
- New supported patterns: `spark:datetime:date_arithmetic` within `query:basic`
- New TODO patterns: `spark:datetime:date_arithmetic.result_semantics`
- Top failure reasons: `result_mismatch (16)`
- Related commit: `feat: coverage round 024 support query:basic (+12 pass, +28 runnable)`
- Global snapshot: `.artifacts/coverage/snapshots/024/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/024/summary.json`
  - `.artifacts/coverage/024/sample-report.json`
  - `.artifacts/coverage/024/broad-report.json`

### Round `025`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:string:small_scalar_family`
- Corpus scope: upstream-derived small string scalar slice from [query:basic.string_small_scalar_family.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.string_small_scalar_family.json)
- Sample cases: `6`
- Broad cases: `6`
- Runnable cases: `6`
- Passed cases: `5`
- New passes this round: `5`
- Failed cases: `1`
- Classified failures: `1`
- Skipped cases: `0`
- New supported patterns: `spark:string:small_scalar_family` within `query:basic`
- New TODO patterns: `spark:string:char.column_argument_type_parsing`
- Top failure reasons: `result_mismatch (1)`
- Related commit: `feat: coverage round 025 support query:basic (+5 pass, +6 runnable)`
- Artifacts:
  - `.artifacts/coverage/025/summary.json`
  - `.artifacts/coverage/025/sample-report.json`
  - `.artifacts/coverage/025/broad-report.json`

### Round `026`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:url:url_encode`
- Corpus scope: upstream-derived url_encode slice from [query:basic.url_encode.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.url_encode.json)
- Sample cases: `3`
- Broad cases: `3`
- Runnable cases: `3`
- Passed cases: `3`
- New passes this round: `3`
- Failed cases: `0`
- Classified failures: `0`
- Skipped cases: `0`
- New supported patterns: `spark:url:url_encode` within `query:basic`
- New TODO patterns: `none`
- Top failure reasons: `none`
- Related commit: `feat: coverage round 026 support query:basic (+3 pass, +3 runnable)`
- Artifacts:
  - `.artifacts/coverage/026/summary.json`
  - `.artifacts/coverage/026/sample-report.json`
  - `.artifacts/coverage/026/broad-report.json`

### Round `027`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:math:expm1`
- Corpus scope: upstream-derived expm1 slice from [query:basic.expm1.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.expm1.json)
- Sample cases: `4`
- Broad cases: `4`
- Runnable cases: `4`
- Passed cases: `3`
- New passes this round: `3`
- Failed cases: `1`
- Classified failures: `1`
- Skipped cases: `0`
- New supported patterns: `spark:math:expm1` within `query:basic`
- New TODO patterns: `spark:math:expm1.column_argument_type_parsing`
- Top failure reasons: `result_mismatch (1)`
- Related commit: `feat: coverage round 027 support query:basic (+3 pass, +4 runnable)`
- Global snapshot: `.artifacts/coverage/snapshots/027/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/027/summary.json`
  - `.artifacts/coverage/027/sample-report.json`
  - `.artifacts/coverage/027/broad-report.json`

### Round `028`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:bitmap:bitmap_count`
- Corpus scope: upstream-derived bitmap_count slice from [query:basic.bitmap_count.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.bitmap_count.json)
- Sample cases: `10`
- Broad cases: `11`
- Runnable cases: `11`
- Passed cases: `3`
- New passes this round: `3`
- Failed cases: `8`
- Classified failures: `8`
- Skipped cases: `0`
- New supported patterns: `spark:bitmap:bitmap_count` within `query:basic`
- New TODO patterns: `spark:bitmap:bitmap_count.binary_literal_type_shapes`
- Top failure reasons: `result_mismatch (8)`
- Related commit: `feat: coverage round 028 support query:basic (+3 pass, +11 runnable)`
- Artifacts:
  - `.artifacts/coverage/028/summary.json`
  - `.artifacts/coverage/028/sample-report.json`
  - `.artifacts/coverage/028/broad-report.json`

### Round `029`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:math:sec`
- Corpus scope: upstream-derived sec slice from [query:basic.sec.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.sec.json)
- Sample cases: `3`
- Broad cases: `3`
- Runnable cases: `3`
- Passed cases: `1`
- New passes this round: `1`
- Failed cases: `2`
- Classified failures: `2`
- Skipped cases: `0`
- New supported patterns: `spark:math:sec` within `query:basic`
- New TODO patterns: `spark:math:sec.column_argument_type_parsing`
- Top failure reasons: `result_mismatch (2)`
- Related commit: `feat: coverage round 029 support query:basic (+1 pass, +3 runnable)`
- Artifacts:
  - `.artifacts/coverage/029/summary.json`
  - `.artifacts/coverage/029/sample-report.json`
  - `.artifacts/coverage/029/broad-report.json`

### Round `030`
- Date: `2026-03-24`
- Target patterns: `query:basic`, `spark:aggregate:avg`
- Corpus scope: upstream-derived aggregate avg slice from [query:basic.aggregate_avg.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:basic.aggregate_avg.json)
- Sample cases: `6`
- Broad cases: `6`
- Runnable cases: `6`
- Passed cases: `0`
- New passes this round: `0`
- Failed cases: `6`
- Classified failures: `6`
- Skipped cases: `0`
- New supported patterns: `none`
- New TODO patterns: `spark:aggregate:avg.unsupported_rel.aggregate`
- Top failure reasons: `result_mismatch (6)`
- Related commit: `test: record coverage round 030 zero-gain stop`
- Global snapshot: `.artifacts/coverage/snapshots/030/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/030/summary.json`
  - `.artifacts/coverage/030/sample-report.json`
  - `.artifacts/coverage/030/broad-report.json`

### Round `031`
- Date: `2026-03-24`
- Target patterns: `query:rowsort`, `query:rowsort:array`
- Corpus scope: upstream-derived rowsort slice from [query:rowsort.rowsort_array.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:rowsort.rowsort_array.json)
- Sample cases: `1316`
- Broad cases: `1316`
- Runnable cases: `1316`
- Passed cases: `275`
- New passes this round: `275`
- Failed cases: `1041`
- Classified failures: `1041`
- Skipped cases: `0`
- New supported patterns: `query:rowsort:array within `query:rowsort``
- New TODO patterns: `none`
- Top failure reasons: `invalid_json_contract (613), result_mismatch (428)`
- Related commit: `feat: coverage round 031 support query:rowsort (+275 pass, +1316 runnable)`
- Artifacts:
  - `.artifacts/coverage/031/summary.json`
  - `.artifacts/coverage/031/sample-report.json`
  - `.artifacts/coverage/031/broad-report.json`
### Round `032`
- Date: `2026-03-24`
- Target patterns: `query:rowsort`, `query:rowsort:expr`
- Corpus scope: upstream-derived rowsort slice from [query:rowsort.rowsort_expr.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:rowsort.rowsort_expr.json)
- Sample cases: `410`
- Broad cases: `410`
- Runnable cases: `410`
- Passed cases: `248`
- New passes this round: `248`
- Failed cases: `162`
- Classified failures: `162`
- Skipped cases: `0`
- New supported patterns: `query:rowsort:expr within `query:rowsort``
- New TODO patterns: `none`
- Top failure reasons: `result_mismatch (82), invalid_json_contract (80)`
- Related commit: `feat: coverage round 032 support query:rowsort (+248 pass, +410 runnable)`
- Artifacts:
  - `.artifacts/coverage/032/summary.json`
  - `.artifacts/coverage/032/sample-report.json`
  - `.artifacts/coverage/032/broad-report.json`
### Round `033`
- Date: `2026-03-24`
- Target patterns: `query:rowsort`, `query:rowsort:functions`
- Corpus scope: upstream-derived rowsort slice from [query:rowsort.rowsort_functions.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:rowsort.rowsort_functions.json)
- Sample cases: `223`
- Broad cases: `223`
- Runnable cases: `223`
- Passed cases: `140`
- New passes this round: `140`
- Failed cases: `83`
- Classified failures: `83`
- Skipped cases: `0`
- New supported patterns: `query:rowsort:functions within `query:rowsort``
- New TODO patterns: `none`
- Top failure reasons: `invalid_json_contract (73), result_mismatch (10)`
- Related commit: `feat: coverage round 033 support query:rowsort (+140 pass, +223 runnable)`
- Global snapshot: `.artifacts/coverage/snapshots/033/global-summary.json`
- Artifacts:
  - `.artifacts/coverage/033/summary.json`
  - `.artifacts/coverage/033/sample-report.json`
  - `.artifacts/coverage/033/broad-report.json`
### Round `034`
- Date: `2026-03-24`
- Target patterns: `query:rowsort`, `query:rowsort:datetime:timestamps`
- Corpus scope: upstream-derived rowsort slice from [query:rowsort.rowsort_datetime_timestamps.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:rowsort.rowsort_datetime_timestamps.json)
- Sample cases: `815`
- Broad cases: `815`
- Runnable cases: `815`
- Passed cases: `134`
- New passes this round: `134`
- Failed cases: `681`
- Classified failures: `681`
- Skipped cases: `0`
- New supported patterns: `query:rowsort:datetime:timestamps within `query:rowsort``
- New TODO patterns: `none`
- Top failure reasons: `result_mismatch (391), invalid_json_contract (290)`
- Related commit: `feat: coverage round 034 support query:rowsort (+134 pass, +815 runnable)`
- Artifacts:
  - `.artifacts/coverage/034/summary.json`
  - `.artifacts/coverage/034/sample-report.json`
  - `.artifacts/coverage/034/broad-report.json`
### Round `035`
- Date: `2026-03-24`
- Target patterns: `query:rowsort`, `query:rowsort:scalar`
- Corpus scope: upstream-derived rowsort slice from [query:rowsort.rowsort_scalar.json](../../rust/bolt_sqllogictest/fixtures/upstream_manifests/query:rowsort.rowsort_scalar.json)
- Sample cases: `306`
- Broad cases: `306`
- Runnable cases: `306`
- Passed cases: `114`
- New passes this round: `114`
- Failed cases: `192`
- Classified failures: `192`
- Skipped cases: `0`
- New supported patterns: `query:rowsort:scalar within `query:rowsort``
- New TODO patterns: `none`
- Top failure reasons: `invalid_json_contract (144), result_mismatch (47), expectation_mismatch (1)`
- Related commit: `feat: coverage round 035 support query:rowsort (+114 pass, +306 runnable)`
- Artifacts:
  - `.artifacts/coverage/035/summary.json`
  - `.artifacts/coverage/035/sample-report.json`
  - `.artifacts/coverage/035/broad-report.json`
## Commit Rule
- If a round adds any newly passing testcase, that round must end with a dedicated git commit.
- The corresponding commit message must include the round id and the coverage delta summary.
- The `Related commit` field in the round entry should point to that exact commit.
