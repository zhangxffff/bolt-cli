use bolt_sqllogictest::parse_fixture;

#[test]
fn smoke_fixture_parses() {
    let content = include_str!("../fixtures/smoke.slt");
    let cases = parse_fixture(content);
    assert!(cases.len() >= 2, "smoke fixture should have at least 2 cases");
}
