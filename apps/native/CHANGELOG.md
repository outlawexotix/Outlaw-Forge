# Native Viewport Changelog

## 0.1.1

- Run Boolean operations and simplification in the background with progress and cancellation.
- Preserve scene state when a mesh operation is cancelled or fails.
- Make Boolean scene replacement explicit and regression-tested so consumed inputs do not remain as duplicate instances.
- Add offline updater selection and installer metadata tests, plus a Windows distribution and installer lifecycle verifier.
- Fix the unsaved-project dialog width binding warning.
- Keep the simplification triangle-cap regression aligned with the 5,000,000-triangle budget.
