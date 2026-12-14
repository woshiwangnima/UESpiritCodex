# Title WBP integration

The production Title page is `/Game/SpiritCodex/UI/Title/WBP_Title`, parent `USCTitleScreen` (`UCommonActivatableWidget`). The Designer overlay contains a fill image using `MI_TitleBackdrop`, a centered menu, heading, and two labeled buttons. Change the layout in Designer, not in `RebuildWidget`. `-run=SCTitleAuthor` is a one-shot editor-only bootstrap for an isolated project; it refuses to replace an existing package.

## Ownership rules

- `ASCAdventureMode` owns the active page. On Title, load the generated class; a missing package is an integration error, not permission to display a native replacement. Remove the outgoing view before adding its successor. Other pages remain native.
- Required controls use `BindWidget`; optional presentation details use `BindWidgetOptional`. Bind button and model delegates on activation, refresh immediately, and remove delegates on deactivation. Focus New on entry and return focus to the viewport on exit.
- Read labels and enabled state from the project MVVM presentation. Submit intents with the displayed revision. Only the coordinator reads or writes profiles; a failed New/Continue must not dismiss Title. The current screen subscribes to the project's `OnChanged` delegate, not a Designer FieldNotify binding.
- UI-domain materials and instances belong under UI/Style. Reference the instance in the Designer brush; materials own presentation only, never game state or command availability.

## Verification

Isolated project: `Z:/SCTitleIntegration-UaZNbo`. `author.log`: authoring succeeded with zero errors/warnings. `integrated.log`: Win64 Development Editor build succeeded. `tests.log`: `SC.UI.Gameplay.Intents` and `SpiritCodex.Adventure.PersistenceJourney` passed. Delivered package and source/config files were compared with the isolated copy. No shared editor session or real save was used.

Not release acceptance: no end-to-end WBP click, focus, defeat/re-entry or cook test. CommonUI activation is direct, not via a CommonUI stack. Verify a fresh load in PIE with an empty transient profile and a seeded fixture, confirm only one view receives input across transitions, then cook and launch the packaged target.
