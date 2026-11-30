# Repository instructions

- Keep data local by default. Make network and AI integrations explicit and opt-in.
- Document data locations and export formats. Preserve compatibility with existing user data and test upgrades when storage changes.
- Keep secrets and personal data out of version control and test fixtures. Use synthetic examples.
- Keep changes scoped to one feature or fix. Update documentation with behavior changes and run the project checks before handing off.
- Record platform support only after verification. Leave release tagging and publishing to the maintainer unless explicitly requested.

## Build and test

Add the exact local build, test, and formatting commands once the project stack is selected.

## Gizmo OS engineering rules
- Build for native 65C02 with documented RP6502 interfaces; maintain independent architecture.
- Use bounded buffers and measured memory budgets; distinguish emulator and hardware evidence.
- Keep stock peripheral firmware intact. Require exact hardware identity and explicit approval before device execution or persistent changes.
- Never commit private device identifiers, local paths, personal data or secrets.
- Keep host tools optional and document storage formats.
- Do not claim build or test support until source and reproducible commands are available.

## HBSS security engineering

Follow [HBSS.md](HBSS.md) and the linked portfolio standard. Apply controls proportionately, record evidence and preserve existing stronger requirements.
