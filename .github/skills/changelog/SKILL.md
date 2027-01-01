---
name: changelog
description: >
  CHANGELOG.md update workflow for the bacnet-stack repository.
  Finds commits on the master branch that have no entry in CHANGELOG.md,
  and writes the missing entries in ASD-STE-100 (Simplified Technical English)
  in the format of the neighboring entries.
  Use when the user asks to update, refresh, or complete the CHANGELOG,
  to write a changelog entry for a commit or pull request,
  or invokes `/changelog`.
---

Update CHANGELOG.md with entries for commits on `master` that are not recorded yet.

## Invocation

- Slash command `/changelog` invokes this skill.
- Optional argument: a commit, a PR number (`#1234`), or a range. Without an
  argument, process every unrecorded commit on `master`.

## Workflow

1. **Find the baseline.**
   - Read the top of CHANGELOG.md. New entries go in the `[Unreleased]`
     section.
   - Find the last commit that updated CHANGELOG.md:
     `git log -1 --format=%h -- CHANGELOG.md`.
2. **List candidate commits.**
   - `git log --format='%h %ad %s' --date=short <baseline>..HEAD`
   - Extract the PR number `(#NNNN)` from each subject. A commit without a PR
     number still needs an entry when it changes user-visible behavior.
3. **Check for existing entries.**
   - For each PR number, search CHANGELOG.md for `#NNNN`. Skip PRs that
     already have an entry.
   - For commits without a PR number, search CHANGELOG.md for the main
     function, object, or file name.
4. **Skip non-notable commits.**
   - Skip dependency bumps (dependabot), CI-only changes, and
     typo or formatting commits.
   - Skip commits that only change CHANGELOG.md, version.h, or `.gitignore`
     unless the user asks for them.
   - Report each skipped commit and the reason in the final answer.
5. **Read each commit.**
   - Use the PR title, the commit message, and the diff:
     `git show --stat <hash>` then `git show <hash> -- src ports apps`.
     Read the test diff only to confirm behavior.
   - Read large diffs in parts. Do not dump all of them at once.
6. **Write one entry per PR.** Follow the rules below.
7. **Insert the entries.**
   - Put each entry at the top of its subsection, so that the newest entry
     is first.
   - Keep the subsection order: `Security`, `Added`, `Changed`,
     `Fixed`, `Removed`, `Deprecated`.
   - Create a missing subsection only when it has an entry.
   - Do not change the `[Unreleased]` header date unless the user asks.
8. **Verify.**
   - Run `git diff -U0 CHANGELOG.md` and check that no added line is longer
     than 80 characters.
   - Check that every processed PR number appears exactly once.
   - Do not run builds or tests. This is a documentation-only change.

## Choose the subsection

| Subsection   | Use for                                                          |
|--------------|------------------------------------------------------------------|
| `Security`   | Buffer overrun, over-read, overflow, underflow, use-after-free, unsafe default, or missing validation reachable from the network or from input data |
| `Added`      | New feature, object, property, service, function, argument, or app |
| `Changed`    | Changed behavior or API (for example a new return type)           |
| `Fixed`      | Defect fix that is not a security issue, and conformance fixes    |
| `Removed`    | Removed code, files, or features                                  |
| `Deprecated` | Features that will be removed later                               |

When one PR has several kinds of change, use the subsection of the main
change. Use `Security` when a vulnerability fix is the main reason for the PR.

## Entry format

- Start with a verb in the simple past tense: `Secured`, `Added`, `Changed`,
  `Fixed`, `Removed`, `Deprecated`.
  Use `Secured` for every entry in `Security`.
- Start each entry with `* ` and indent continuation lines by two spaces.
- Wrap at 80 characters.
- End the last sentence with the PR number in the form `(#1234)`.
  For several PRs, use `(#1234, #1235)`.
- Use one entry for each PR. Merge PRs only when they change the same
  feature and the final result is easier to describe as one change.
- Keep the entry factual. Describe only what the diff does.
  Do not describe intent, benefit, or history that the diff does not show.

Example:

```markdown
* Secured the cJSON parse_string() function to reject a string that ends with
  a backslash. This prevents a one-byte read past the end of the buffer.
  Added a unit test for this case. (#1572)
```

## Writing rules (ASD-STE-100)

For more detail, use the `asd-ste100-skill` skill when it is available.

- Use short, simple sentences. Use at most 25 words in a sentence.
  Use one idea in a sentence.
- Use the active voice and the simple past tense, for example
  "Fixed ..." or "Added ...". Use the simple present tense to describe what
  the code does now, for example "The function returns 0."
- Use approved, unambiguous words. Do not use idioms, slang, or figurative
  language.
- Use the same word for the same thing every time. Do not use synonyms to
  add variety.
- Do not use "-ing" forms or the passive voice when a simple verb is
  available.
- Use technical names exactly as they appear in the code: functions,
  objects, services, properties, files, and macros. Write functions with
  parentheses, for example `bacnet_ltrim()`.
- Do not use PR-title prefixes such as `fix(...)` or `feat(...)` in the text.
- Do not add the author name, commit hash, or issue text.

## Output

After the edit, give a short summary:

- The number of entries added for each subsection.
- The PR numbers that were skipped and the reason.
- Any decision the user may want to change, for example a PR that you merged
  into one entry or a subsection that you chose for a mixed change.
