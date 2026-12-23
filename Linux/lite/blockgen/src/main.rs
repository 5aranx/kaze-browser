use adblock::lists::FilterSet;
fn main() {
    let mut set = FilterSet::new(true);
    let lines = std::io::stdin().lines().map(Result::unwrap).filter_map(|line| {
        let host = line.strip_prefix("||")?.strip_suffix('^')?;
        (host.contains('.') && host.bytes().all(|c| c.is_ascii_alphanumeric() || b".-".contains(&c)))
            .then(|| format!("{line}$third-party"))
    }).collect::<std::collections::BTreeSet<_>>();
    set.add_filter_list(lines.into_iter().collect::<Vec<_>>().join("\n"), Default::default());
    let (rules, _) = set.into_content_blocking().unwrap();
    assert!(rules.len() > 1000);
    let mut output = serde_json::to_value(rules).unwrap();
    // All generated rules already require third-party requests. Keep Kaze's
    // first-party cosmetic selectors active on the top-level document.
    output.as_array_mut().unwrap().retain(|r| r["action"]["type"] == "block");
    for rule in output.as_array_mut().unwrap() {
        if rule["action"]["type"] == "block" {
            let pattern = rule["trigger"]["url-filter"].as_str().unwrap();
            let (_, host) = pattern.split_once(")?").unwrap();
            let host = host.strip_prefix("([^/]+\\.)?").unwrap();
            rule["trigger"]["url-filter"] = format!(r"^https?://([^/]+\.)?{host}[:/]").into();
        }
    }
    serde_json::to_writer(std::io::stdout(), &output).unwrap();
}
