# Native Viewport Changelog

## 0.1.2

- Keep other models in the scene when using Repair or Auto Orient on the first model.
- Fix errors when saving and reopening projects, including folders with spaces in their names.
- Preserve hidden models during group transforms and saves.
- Give newly added models unique IDs after reopening a project.
- Show the release version in the Windows installer's file properties.

## 0.1.1

- Run Boolean operations and simplification in the background with progress and cancellation.
- Preserve scene state when a mesh operation is cancelled or fails.
- Make Boolean scene replacement explicit and regression-tested so consumed inputs do not remain as duplicate instances.
- Add offline updater selection and installer metadata tests, plus a Windows distribution and installer lifecycle verifier.
- Fix the unsaved-project dialog width binding warning.
- Keep the simplification triangle-cap regression aligned with the 5,000,000-triangle budget.
