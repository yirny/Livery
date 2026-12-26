# Design principles

The yardstick for Livery's design decisions, proposals and reviews. When a point rests on a
principle or breaks one, name it. Weigh them with the project's own rules in CLAUDE.md
(uninstall safety, confirmed writes, the simplest design that works, the cost of normal play);
when two collide, state the trade-off and recommend.

## How this list is written

- A principle states a purpose and a yardstick, not a ban on a means. A means is judged by its
  cost, side effects, how often the case arises and how serious the problem is; a means usually
  best avoided is written as a guideline with the cases where it serves.
- A principle drawn from a concrete failure keeps that case and the reason beside it, so it can be
  reopened. Banning the means that failed once would also rule out the cases where it is right.
- Strict invariants are allowed where a result must hold (no real item lost or duplicated). Keep
  the result protected apart from the means that protect it, and restrict no means beyond it.
- Fewer principles, each easy to apply in a single decision, over many: a new idea first goes into
  an existing principle, as a supplement or a weighing rule.

## Principles

The general ones: agency (automate what the player delegated, take nothing they did not),
psychological ownership (equal for the system is not equal for the player), a mental model that
predicts results, immersion as consistency the player accepts rather than realism, control at the
level of intent (automating low-level steps raises high-level control), predictable defaults,
discoverability at the moment of need, cognitive load. The numbered ones below refine them.

1. **What the user learns is a fitting mental model, not the internal machinery.** Where an
   internal state changes what the user can do or what happens, give the information to understand
   the difference (`Held by` / `Worn by` on a loan). Hiding the machinery is not the aim; being
   usable without knowing it is.
   - Understood as it is, the machinery predicts results: show it as it is (the Wardrobe storage
     is both a mechanism and a natural model: the player sees three places an item can be, their
     inventory, an NPC's and the Wardrobe).
   - Complex, but an abstraction still predicts results: show the abstraction (how a loan or a
     copy is tracked is never shown).
   - An abstraction would hide a result that matters: explain the machinery as far as needed
     (whether an item is a real one or a copy decides whether it can be given away, so that is
     said where it decides).
   The number of internal systems need not equal the number of concepts to learn. Complexity
   inside is welcome when it buys a simpler result; complexity the user must learn has to pay for
   itself in results they can predict (the items kept for the player's outfits have no setting and
   nothing to operate, only a tooltip where they show).
2. **Automate what was delegated, never take away what was not; keep the result visible.**
   Automation reaches only as far as the delegated purpose reasonably leads (saving an outfit
   delegates keeping its items; changing what is worn is a separate act). Do the delegated work
   inside the same operation: a deferral is right only where doing it now would break something
   the user values more, and where its end is easy to understand. Control need not be a setting or
   a confirmation: a clear report plus an easy correction afterwards (the store log + Retrieve) is
   enough when the item's whereabouts are clear, nothing is lost, taking it back is cheap, a
   partial retrieval keeps the rest reachable and the count shown is what can be retrieved. An
   irreversible result (a gift that may not come back) still deserves a word before it. When users
   keep undoing an automation, question the automation, not the undo. The delegated operation is
   also the limit on other actors: it never changes the gear of someone it was not about, and an
   item coming back or becoming available never starts a dressing by itself (whoever needs it gets
   it at their own next dressing).
   - **Management beyond the purpose:** taking on management larger than the purpose at hand needs
     care. Weigh the user value against upkeep, later behaviour and side effects, and prefer the
     smaller scope when the result is the same. Case: keeping the current clothes after a Create
     without Apply by a temporary outfit was dropped; it would have taken on future dressings,
     locks, conflicts with other mods and quests, NPC groups, deaths and assignments for a
     short-lived purpose, and a smaller way existed. Lasting management is right where its value
     carries it: the restore to the own clothes after a situation ends (no outfit lost to a
     temporary change), a designation kept while its item is away (the long-term intent), the
     tracking of loans (no real item lost or duplicated), the restore data kept across saves (no
     intent lost to an interruption).
3. **A save records an outfit and keeps its real items; it does not optimise gear or change what
   is worn unasked.** Automatic storing never spoils clothes the user expects to stay on (a
   cold-weather piece, a key enchanted item), above all never leaves anyone undressed; a save does
   not swap a worn item for a better one. Gear Livery itself lets them go on wearing
   (`Gear in unused slots`; the player always) stays on at a save, on loan, and is stored at their
   next change of outfit. One accepted departure, a compromise: Create without Apply redresses by
   their rows and stores a saved item only where Livery would take that gear off anyway. Protect
   also what a promised later state needs, not only what is worn now: clothes an actor would go
   back to (their Default, a release) are never taken from them.
4. **Keep choices that mean something as gameplay; cut clerical work and needless self-restraint.**
   An intent the operation itself expresses (picking an item from the player's inventory, saving
   an outfit, dressing without saving) is not overridden by a global setting; a global setting
   suits a lasting preference only. When a new feature weakens a setting's reason to exist,
   question the setting before adding exception UI for it. Offer detailed control at the
   granularity that demand and meaning justify, not for completeness.
5. **Balance by default, no sealed loopholes.** Do not strictly block steps a player takes on
   purpose to cheat, and never make normal use awkward to close a deliberate loophole (a copy the
   player sells or drops is not chased). But offer nothing that invites cheating in normal outfit
   management (nothing that reads as general storage, such as storing all equipment), and close
   what normal use can trigger by itself: a generated copy never passes as a real item on Livery's
   own paths, and managing an NPC is not a licence to take their property. The rules themselves
   prevent unintended damage to the game's economy in normal play: the Wardrobe manages one plain
   item per armor (plain: no player enchantment, tempering or name), and a managed plain item is
   never lent to an NPC, who wears a copy. The default keeps the game's economy (Actual items
   only); an option that loosens it says so in its tooltip. Immersion means consistency the player
   can accept, not strict realism.
6. **Automate a choice with a clear better / worse; leave to the user a choice whose answer
   depends on use.** Tempering has a clear better: the best available item at every dressing,
   never designated one by one. A player enchantment depends on use: only the kind the user
   designated, never another enchanted one in its place. A lasting designation records the kind of
   item (armor, player enchantment, the player's name for it; tempering ignored), not one
   individual, and gives no claim on stock. Supply among actors: for each armor and kind the
   player's outfits in use need (the Default, enabled situations, random candidates with a weight,
   layers, what they wear; less what a row leaves off), one available item stays for the player,
   so followers do not take the last one automatically; when the designated kind is unavailable
   the unenchanted fallback is reserved by the normal supply rule; the plain item counts as the one
   that remains; the best tempering is not guaranteed; nobody is stripped for it. Keep three
   questions apart: what the page lets one choose, how the chosen item moves, what the outfit keeps
   for later.
7. **Never erase the user's long-term intent because something cannot be done right now** (a
   designated item that is away keeps its designation; saving an outfit's default does not
   overwrite another actor's own choice).
8. **A UI session is not the user's unit of work; a change in the game world comes at a moment the
   user can predict, with a way to undo before it.** While they compare or try on, keep the
   candidates and the controls stable (no recomputed lists, no surprise scrolling or
   re-expanding). Ticks on the Dress page are a try-on: real items move only at an act that means
   it, and until then everything can be undone. A leave the user chose and knows will commit may
   commit (closing the window, switching the target, saving or updating an outfit, leaving the
   collection editor by Back, Dress with Collection... or the close); an incidental transition (a
   tab move, an autosave, a forced close, which is not the user's act) never does. A tick is for
   that wearing only and records no lasting designation; a lasting per-actor choice is made by the
   control that says so (the item dropdown). Judge the need for a confirmation by the state change
   it guards, not by the screen being left.
9. **Show what the user already knows exists; not every internal state.** A list of items starts
   from the user's perception: whatever the normal inventory tells apart (enchantment, name,
   tempering) is told apart, and rows merge only when they have the same source, stack as one in
   the normal inventory and give no meaningful difference in outcome. A control that chooses a kind
   lists kinds (the item dropdown has one entry per player enchantment and name, none per
   tempering, which is never chosen there). A setting never makes a known item disappear; show the
   constraint and the way out instead (greyed with its reason, not hidden). Filters the user chose
   by name (`Exclude favorites`) are not hiding. Beyond that, balance predictability against the
   amount of information: disclose details at the moment they are needed (tooltip, dropdown entry,
   neutral marker), but always leave a way to find out why. More rows is accepted; add a layer
   (folding, a submenu) only where the length of a list hinders the task more than the hidden level
   costs (the Dress page's headings fold, and Recently Saved starts closed).
   - **A warning colour means there is something to act on.** A warning icon or a mark takes a
     warning colour only for an anomaly the user should deal with (a situation that is never
     worn: reorder or edit it). A state worth knowing but needing no action gets the same mark
     in the text colour (an outfit's item an NPC has on loan; a substitute worn for a saved item
     that is away or could not be found). A colour spent on what needs no action reads as a
     fault and stops being noticed where it matters.
10. **Management of a real item starts only by an act that means it**: a save or an update, within
    the pieces it saved or changed, or an explicit Store. Wearing, ticking or carrying an item
    never makes it managed. A partial update of saved content changes neither the management state
    nor the designations of the parts it did not change: an update stores and designates only the
    armor it adds and the pieces it explicitly designates again, as the Edit page's Done; tick
    history and a tempering-only difference do not count. An item taken out with Take is not
    managed again by an update of another piece, and a substitute worn for a missing item does not
    replace the designation. Create judges every saved piece.
11. **Valuable real items go automatically only where the player can get them back and where they
    matter**: the Wardrobe's managed items are lent automatically to followers only (the teammate
    flag), with no setting. Not to a spouse who is no follower, another NPC with Full management or
    a group's member: outfits on ordinary NPCs are mostly for looks, and an item cannot be recalled
    from an NPC whose 3D is not loaded. Losing the status recalls nothing and undresses nobody;
    only new loans stop. An explicit loan to a non-follower is refused too, greyed with its reason;
    the way to give one is Take plus a hand-over from the player's inventory.

### Weighing rules

- When two consistencies compete, the state change the user notices in daily play wins over
  internal tidiness (whether an item leaves the player's inventory decided Inventory only's rule;
  "stored at the save" and "never undressed" decided the departure in 3).
- Items the player made, improved or named carry ownership and agency; undistinguished plain items
  are interchangeable resources by explicit abstraction. A hypothesis to check against real
  reactions, not a finding.
- Accepting a behaviour as a compromise is not claiming the user wants it: record it as an accepted
  exception with its reason, so it can be reopened, and never justify it as the user's intent.
- "It can be restored" does not make a change free: when the result the user sees is the same,
  prefer the way with no state change in between (an unequip and re-equip fires effects and
  scripts and may pick another item).
- Whether a cheat is possible and how easy it is are separate questions; ease counts too (the
  Wardrobe is at hand anywhere, a chest is not).
- A release of Livery's management brings back the state from before it: their own clothes on,
  their own items theirs.

Provisional, not a principle: there is no dedicated way to store an NPC's own real item; items the
target carries are ordinary dropdown candidates with no Store, and a tradable NPC's item can be
taken in the trade menu and stored from Your Inventory. Reopen when play feels unnatural or users
report it.

## Player-facing text

Style rules (vocabulary, capitals, tooltip lines, the term map) are in CLAUDE.md §0; this section
is how to judge what a text says.

- **The fun of outfits comes first.** Livery supports collecting outfits, changing clothes and
  finding what suits a character. The UI succeeds when players do what they mean without reading
  explanations; it never asks them to understand every feature or the internals (principle 1).
- **Weigh what a sentence gives against what it costs to read.** Before keeping a sentence, ask
  what the player would be stuck on without it and what it makes easier; check that the length
  does not take away the wish to try the feature.
  - Give what most players want at that moment: why a control cannot be used, who a change
    reaches, when it commits, whether a real item comes back.
  - A question the player has not asked yet still earns an answer when it prevents an unintended
    loss, makes trying safe, or shows a way to enjoy a feature (`Until then, you can change your
    mind.` encourages a try-on).
  - Otherwise leave out what the context already says: the heading, an icon, the sentence next to
    it, the options, the confirmation, and what Skyrim and SkyUI taught. Do not repeat it to make
    each sentence stand alone. Case: the condition target's tooltip says `Lydia: checks this
    character` and not that every wearer shares the rule; that question arises only in another
    character's window, which names that character anyway.
  - A serious result is never told only in an optional tooltip (the Revert changes popup names the
    point it returns to, though the link's tooltip does too).
- **Fit the text to where it is read.** Texts seen often are short and use the game's words; a
  first-run notice gives the overview and the next step; a setting tells its options apart; a
  confirmation says what happens once confirmed.
- **Name an internal difference where it changes a decision or a result** (principle 1), judged
  per place: `copy` is left out of the frequent status marks (`From the Wardrobe.`) and named where
  it decides something (an item that cannot be given, a substitute, Wear a Copy, the settings).
- **Tell an action from a state by its form.** A button's tooltip says what the act does
  (`Have Lydia wear Fur Armor now.`); a status says what holds now (`Lydia is wearing Steel Armor
  for Cold.`); what happens later says so (`They will change into Fur Armor when you next meet.`).
  Both can show at once without being confused.
- **Counts read right at 1.** A count that is often 1 has a singular sentence of its own (an ID
  ending in `One`), never `item(s)`; a count line whose noun the context gives drops it
  (`{0} of {1} selected`).
- Brevity and the rhythm of the whole text come first; trust the reader's competence; a light joke
  that carries the reason is fine. Still flag a wrong label, broken markup, a wrong name, grammar.
