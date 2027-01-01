# Development policy

1. Open a GitHub issue **before implementation**. Classify it as feature, bug, improvement, documentation or maintenance; describe the goal/problem, scope, acceptance criteria and planned verification.
2. Implement the smallest coherent change and reference the issue in commits or pull requests. Preserve existing behavior unless the issue explicitly changes it.
3. Increment the patch version by one (`+0.0.1`) for every coherent change, including fixes, benchmarks and documentation. Update manifests, displayed versions and changelog together. Preserve historical tags and benchmark versions.
4. Run relevant local tests, builds, linters and regression checks before publication. Add tests for changed behavior; benchmark performance claims against a reproducible baseline and identify the test environment.
5. Update README, changelog, relevant documentation and roadmap before publication. Record user-visible changes, compatibility impact and verification evidence; never publish private data or credentials.
6. Publish the change and verify the hosted CI for the exact published revision. Never silence failures, disable required checks, skip tests to obtain a green status or claim passing results that were not observed.
7. Close the issue only after acceptance criteria and verification pass; link the published revision and CI evidence. If required checks fail, are pending or cannot be verified, keep the issue open and explain the blocker. Where no hosted CI is configured, explicitly document the limitation and keep implementation verification work pending until an appropriate check is established.

8. All releases below version 1.0.0 (including 0.x, 0.x.y and alpha/beta/RC variants) have status **Testing**. Publish them as GitHub pre-releases with a `[Testing]` prefix in the release title. Never mark them as stable or latest stable. Stable releases are permitted from 1.0.0 only after the required verification passes. Preserve existing tags and release assets when correcting release metadata.

This policy applies to future changes across repository branches; it does not retroactively alter release numbers or existing history.
