# Document standard

Every topic document follows this shape so that people can skim it and Claude can parse it. Folder `README.md` files are short indexes instead: what the folder covers, one line per document, and how the documents fit together.

## Header

```yaml
---
title: Turret aiming
area: 02-simulation/weapons
milestones: [M4, M5]
depends_on: [02-simulation/flight/rigid-body.md]
status: draft
---
```

`depends_on` paths are relative to `docs/`.

## Sections, in this order

1. **Summary.** Two to four sentences: what it does and the main choice made. No "this document describes".
2. **Design.** How it works: the maths, the data, the order of steps, the edge cases. Use formulas in plain text code blocks. Sub-headings as needed.
3. **Parameters.** Table: `Name | Starting value | Range | Source`. Source is a link, `estimate`, or `tuned`.
4. **Data.** Components and file fields, as short struct or JSON examples.
5. **Commands.** Table with exactly these columns: `Command | Arguments | Effect`. Only commands this document owns. Write "None" if it owns none.
6. **Queries and events.** Table: `Path or event | Returns or carries`.
7. **Performance.** Budget in ms or MB, naming a reference scene, and the technique that reaches it.
8. **Tests.** Table: `Test | Setup | Passes when`. Each must be runnable by the headless runner or by image comparison, with a number to check.
9. **Build steps.** Numbered. Each starts with its milestone, such as `M3:`. Each is small enough to finish and test on its own. When one is finished and tested, mark it `1. [x] M3: ...`. The [roadmap](../06-roadmap/README.md) collects these lines, so progress is recorded in one place only.
10. **Open questions.** Only real ones. Leave the section out if there are none.
11. **Sources.** Links actually opened. Mark anything from memory as `from memory` where it is used.

## Writing rules

- 900 to 2,000 words per document. Split a topic that needs more.
- Plain words, short sentences, numbers with units. No marketing tone.
- State one choice, not a survey. Mention a rejected option only when someone would otherwise pick it.
- Never contradict [conventions](conventions.md) or [decisions](decisions.md). If one is wrong, say so in the hand-back, do not work around it.
- Do not invent precision. Mark guesses as `estimate`.
