# Changelog style

Rules for the Nexus changelog, kept in `docs/nexus-changelog.txt`.

## 1. Purpose

A changelog lets a player see what an update changes in a short read. It is not a manual: the Nexus description and the README carry the details, how-tos and uses.

- New feature: what the player can now do.
- Changed behavior: what differs from before.
- Fix: what was wrong.

Being correct and useful does not earn a place: cut what the changelog's purpose does not need. In a large update, the list as a whole staying readable outranks the completeness of any one entry.

## 2. What stays, what goes

Keep:

- A change to how players already use Livery.
- An automatic change to existing settings or data.
- Anything that can cause behavior the player did not intend, even when it follows from the sentence before (`Previously inactive situations or groups may now apply.`).
- Exceptions that decide whether an item is lost.
- The setting a new feature needs before it works.
- How to reach a feature that is hard to find in the window.

Cut:

- What the window shows by itself (a warning mark, a tooltip).
- Detailed rules and side benefits.
- Explanations that only make sense once the player has tried the feature.
- What the description or the README explains.
- Minor fixes, and fixes of behavior that was never meant to work: these go under `A few minor fixes.`
- Minor changes to the window's look or layout: these go under `A few minor UI improvements.`

## 3. Order

1. Major new features.
2. Changes that matter to players updating from the last version.
3. Other new features.
4. Other changes and improvements, ending with `A few minor UI improvements.` when there are any.
5. Fixes, ending with `A few minor fixes.`

Order by importance to the player, not by kind of change; new features may fall into two runs.

Judge importance from the effect on play, never from the kind of change alone (irreversible, changes existing use). Weigh together:

- how many players it reaches, and how often in normal play;
- how severe the effect is, and whether it can be undone;
- whether a setting avoids it;
- whether the player must know before updating;
- whether players are likely to rely on the old behavior (intended feature, or something that only happened to work).

A change that follows only from turning a new feature on weighs less than one that reaches every player on update.

## 4. Format

- `Version X.Y.Z` on its own line, then one entry per line. No headings, bullets or Markdown: the Nexus changelog field takes none.
- Newest version first.

## 5. Wording

- Describe what the player experiences, not what the code does.
- Never promise more than Livery controls. Where a result-first sentence would, say what Livery does instead (`are never removed`, not `are always dropped`). Take most care with lost items, changed data and other mods.
- Use words an English-speaking Skyrim player knows; American spelling.
- Short sentences over one loaded sentence. A fragment is fine when it is clear (`Configurable under Corpse loot.`).
- Start with `Added` or `Fixed` where it fits.
- No promotional adjectives, no case for a feature's value.
- When a setting adjusts or avoids a change, name the setting.
- When a change exists to keep old behavior after another change, say that the behavior is kept (`Cold now includes an Outdoors condition to keep its previous behavior.`).
- Name the control that was added when one word settles it (`Added Duplicate buttons for outfits and groups.`).
- Place a control only as the window really has it (`on each assigned outfit's row`, not `next to an outfit`).
- Examples for a new feature: ones a Skyrim player pictures at once (`such as cloaks and hoods`).

Shortening is not a goal in itself: weigh what a phrase tells the player against its length. To make a line clearer, look for a better word before adding a sentence.

## 6. Capitals

- A named feature, where the line introduces it or refers to it as a feature, takes Title Case: NPC Groups, Layered Outfits, Custom Situations, Collections, Selection Chances.
- The things a feature handles stay lower case: outfits, groups, situations, collections (`Added Duplicate buttons for outfits and groups.`).
- Page names and labels are written as in the window: Dress, Situations, `Unequip All`, `Equip All`, `Refresh`.
- A settings label or option name (first word capitalized only) is written in double quotes: `"Player equipment"`, `"Inventory only"`, `"Release everyone"`. Title Case labels of the window take none.

## 7. Reviewing a draft

Check each line against the code and the label it names, then ask whether the changelog needs the line at all. A cut must never make a line wrong, or hide an effect on players who update.
