# N10 — integrated qualification and maintenance

After every increment run relevant portable C host tests, 65C02 model
tests, package tests, SDK example and firmware builds; include legacy
reference tests only when affected and distinguish them. Track actual
RAM/flash/CPU timing, GPIO ownership, USB polling and watchdog behavior.
Verify dependencies/licenses and SBOM/provenance as appropriate. Test cold
boot, sustained operation, input reconnect, missing/corrupt media,
network disabled, authentication failures, app return and recovery.
Measure production bus timing only with approved hardware procedure;
diagnostic paced operation is not full-speed qualification. Preserve
prior exact UF2s and stock recovery; separate RIA/VGA/network/storage
variants until proven. Never flash without owner approval, exact target
identity and hash; never access PicoCalc. No tags or releases. Keep CI
honest and reproducible. Report commit, tests, artifact path, SHA-256,
limitations, physical steps and what requires owner input. Keep README,
roadmap and PROGRESS accurate, no hype. Continue independent host work
when physical testing blocked, but don't mark physical checks passed.
