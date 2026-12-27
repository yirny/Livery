# Livery UI 新設文言一覧（v1.3.1 以降）

`src/Strings.h` の v1.3.1（v1.3.0 と同じ表）と main（f823491。2026-12-18 の英文改修とアイテムのドロップダウンの改修を反映）の比較。新設 167 件（うち既存の件数の単数形 9 件は最後の節）、英文が変わった既存の文言 26 件（最後から 2 番目の節）、削除 40 件（一覧なし）。
「【保留】」の印は今回の英文改修で見直していない文言（アイテムのドロップダウンの改修と並行していたため）。
新設分の日本語訳は `Livery_JAPANESE.txt` にまだ 1 件もない（リリース前に一括で翻訳する方針）ので、日本語列はすべて —。
形式は docs/memo-strings-review.md と同じ。場面: その文言を表示する部品。「↑の」は直前の行を指す。⏎ は改行（`\n`）。

## 共通（ページ名、ボタン、灰色化の理由）（1 件）

<sub>Words the window uses on several pages: page names, buttons, reasons a button is greyed.</sub>

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSomeItemsNotLoaded | 衣装行の右端の警告マークのツールチップ（Wardrobe・Load・Save ページ Update タブ・Situations の衣装一覧、Situation List の衣装行） | Some items in this outfit could not be loaded. | — | 全文。読み込まれていないプラグインのアイテムを含み、1 つ以上は読み込まれているときのみ。1 つも読み込まれていなければ警告マークに文はなく、行全体のツールチップ kNoLoadedPiece が出る。Missing items ポップアップの kMissingItemsBody と同文 |

## Dress ページ（7 件）

<sub>The Dress page: its title, item list, Live Preview and its buttons and popups.</sub>

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kPlayerHelpNoCopies | Dress ページ（NPC 対象）のアイテム一覧、「{0}'s Inventory」小見出しの (?) ツールチップの最終行 | Copies created by Livery cannot be transferred. | — | 全文。プレイヤーが Livery の作った複製しか持たない防具を一覧から外したときのみ付く。前に kPlayerHelpMove（または kPlayerHelpCopy）と kPlayerHelpNotListed(Favorites) |
| kAddFromTitle | Load ページの見出し（Dress ページの Add from Wardrobe... / Collection... リンクから開いたとき） | Add from {0} | — | 見出し。{0} = kPageWardrobe「Wardrobe」または kCollection「Collection」（タブのアイコン付き）。下に対象の要約行。リンクの kAddFrom「Add from」と揃える |
| kCollection | ↑の {0}（コレクションから追加するとき） | Collection | — | 語のみ・短く。単数。リンク kAddFromChest「Collection...」、タブ名 kPageChests「Collections」と揃える |
| kGiveItemsQuestion | Dress ページの Give items ポップアップの 1 行目（フォロワーでない NPC にプレイヤーの所持品のアイテムが渡るチェックのまま、ウィンドウを閉じる・対象を切り替えるとき） | Give items to {0}? | — | {0} = NPC 名。全文。ボタン Give / Discard Changes / Back |
| kGiveItemsBody | ↑の 2 行目 | These items will move from your inventory to {0}. | — | {0} = NPC 名。全文。下に渡るアイテムの一覧（アイコン付き） |
| kGiveItemsNotFollower | ↑のアイテム一覧の下の行 / Save ページと Dress ページの Update ポップアップの「{0} of your items will be given to {1}.」行のツールチップ | {0} is not your follower, so you may not get them back. | — | {0} = NPC 名。全文。「them」= 渡るアイテム |
| kGive | Give items ポップアップのボタン | Give | — | ボタン名・短く。Discard Changes（kDiscardChanges）・Back と並ぶ。押すとアイテムを渡して閉じる／切り替える |

## Save ページ（5 件）

<sub>The Save page: its Create and Update tabs and the Update tab's popup.</sub>

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kCreateAndWear | Save ページ Create タブで Wear Now をオンにして Create したときの確認ポップアップの確定ボタン | Create and Wear | — | ボタン名・短く。デフォルトの衣装を置き換えると告げるポップアップで出る（シチュエーションを提案するポップアップは Yes / Cancel）。Cancel と並ぶ。グループ対象では kCreateAndApply。Update タブ版は kSaveAndWear |
| kApplyNowUpdateHelp | Save ページ Update タブの Wear Now チェックボックス横の (?) のツールチップ | Wear the updated outfit immediately. | — | 全文。選んだ衣装を着ていないとき（未選択時も）。チェックはウィンドウを開いたときオフ。Off: 行なし（Update とチェックの組み合わせで分かる）。グループ対象では kApplyNowUpdateGroupHelp。Create タブ版は kApplyNowHelp。Save only のウィンドウには出ない |
| kApplyNowGroupHelp | Save ページ Create タブの Apply Now チェック（対象がグループのとき）の (?) のツールチップ | Apply the new outfit to the group immediately. | — | 全文。グループの行を変えるだけで、個々の NPC がすぐ着替えるとは書かない。個人用は kApplyNowHelp |
| kApplyNowUpdateGroupHelp | Save ページ Update タブの Apply Now チェック（対象がグループで、選んだ衣装をプレビューが着ていないとき）の (?) のツールチップ | Apply the updated outfit to the group immediately. | — | 全文。kApplyNowGroupHelp と同形。個人用は kApplyNowUpdateHelp |
| kApplyNowWornHelp | ↑同（選んだ衣装を今着ているとき） | This outfit is already being worn.⏎ Changes take effect when you save. | — | 2文、各行改行。着ている衣装または重ね着用衣装を選んだとき、チェックはオンのまま灰色化。オン固定の理由と反映時点（Update タブの保存）を示す。Off: 行なし |

## アウトフィット一覧と詳細、Load ページ（2 件）

<sub>The outfit lists (their search, header and counts), an outfit's details and the Load page.</sub>

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSearchFound | 検索欄の下の行：衣装一覧（Wardrobe・Load・Save ページ Update タブ・Situations）/ Add spell ポップアップ / Groups ページの派閥・種族ピッカー | {0} found | — | {0} = 一致件数。断片・短く（小さい字）。検索中のみ。1 件以上は緑、0 件は灰色 |
| kSortByCustomOrder | 衣装一覧の見出し行左端のグリップ列のツールチップ | Sort by custom order.⏎ Drag outfits to reorder them. | — | 2 行。クリックで Custom の並び順にする。kSortByIcon と対。グリップ列のある一覧のみ（Save only のウィンドウには出ない） |

## Wardrobe ページとそのポップアップ（27 件）

<sub>The Wardrobe page, its popups and the Apply popup it shares with Create and Apply. An Apply question's values: {0} the outfit, {1} the situation (Offer) or the character (ApplyAs, ApplyFor), {2} the situation; "Create" and "Edits" forms save the outfit or the changes first.</sub>

### 名前欄・項目のラベル

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kNameIconLabel | アイコン欄付きの名前欄の上のラベル（Save ページ Create New Outfit・Update Existing Outfit タブ、Edit ページ、New category ポップアップ、カテゴリーエディタ、New collection ポップアップ、コレクションエディタ） | Name / Icon | — | ラベル（大文字で描画）。短く。欄は左がアイコン、右が名前。Update Existing Outfit タブではアイコンは表示のみ。コレクションではアイコン欄が色の選択（ツールチップ kCollectionColor） |
| kOptionsLabel | Save ページ Create New Outfit タブの Layered outfit・Keep items beneath チェックの上のラベル / Situations の Edit situation ポップアップ左列の Random Outfit (for {0})・Unequip weapons の上のラベル | Options | — | ラベル（大文字で描画）。短く。Edit ページには節ラベルなし |
| kItemsLabel | Save ページ Create New Outfit タブのアイテム一覧（チェック）の上のラベル | Items | — | ラベル（大文字で描画）。短く。Options の下。一覧の下に件数行と Wear Now チェック。チェスト編集の kChestItems（Items）と同じ英語 |

### Wardrobe ページ右列（対象ごとのアイテム）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kItemsForLabel | Wardrobe ページ右列、選んだ衣装の名前の下、アイテム一覧（チェック）の上のラベル | Items for {0} | — | {0} = 対象名（キャラクター名。プレイヤーも名前。グループではグループ名）。ラベル（大文字で描画、名前の ASCII も大文字になる）。右に (?)（ヘルプは下の kItemsForHelp 系）。一覧の下に件数行 kItemsSelected |
| kItemsForHelp | ↑の (?) ツールチップ（NPC・プレイヤー。Wear Now が使う行がこの衣装を持つとき＝チェックが自動保存される） | Choose which items {0} wears from this outfit.⏎ Changes affect only {0}. | — | {0} = キャラクター名（2回）。2行。チェックは最後の変更の約0.5秒後にその行だけに保存。kEditOutfitTip「Changes affect everyone who uses it.」と対 |
| kItemsForHelpWearNow | 同（NPC・プレイヤー。その行がこの衣装を持たないとき＝チェックは Wear Now で書き込む） | Choose which items {0} wears from this outfit.⏎ Changes apply when you press Wear Now. | — | {0} = キャラクター名。2行。「Wear Now」はボタン名 kWearNow と一致させる。グループのメンバーが今着ていない衣装もこれ |
| kItemsForHelpGroup | 同（対象がグループで、グループの行がこの衣装を持つとき） | Choose which items group members wear from this outfit.⏎ Changes affect only this group. | — | 2行。値なし。チェックは group-rows.json の行に自動保存。着るのはグループのメンバー |
| kItemsForHelpApply | 同（対象がグループで、行がこの衣装を持たないとき） | Choose which items group members wear from this outfit.⏎ Changes apply when you press Apply to {0}. | — | {0} = グループ名。2行。「Apply to {0}」はボタン名 kApplyToActor と一致させる（ボタンでは名前の前に人物アイコン） |
| kItemsForHelpMember | 同（対象がグループのメンバーの NPC で、今着ている衣装（ベースか重ね着）を選んだとき） | Choose which items {0} wears from this outfit.⏎ Changes last until the situation changes or {0} leaves the area. | — | {0} = NPC 名（2回）。2行。行は書き換えず Dress ページと同じ調整（ADJS）になり、グループのメンバーのまま |

### Edit ページ：読み込まれていないアイテム

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kItemNotLoadedOne | Edit ページ、Revert Changes の下の警告行（読み込まれていないアイテムが1つのとき） | {0} item is not loaded. | — | {0} = 1。全文。先頭に警告の三角。ホバーでプラグイン名ごとのアイテム一覧。直後に Clean Up リンク。衣装に未読込アイテムがあるときだけ出る |
| kItemsNotLoadedMany | 同（2つ以上のとき） | {0} items are not loaded. | — | {0} = 数（2以上）。全文。kItemNotLoadedOne と対 |
| kCleanUp | ↑の行の文の直後のリンク | Clean Up | — | リンク名。短く。Missing items ポップアップ（Remove / Cancel）を開き、Remove で未読込アイテムを衣装から外す。確認だけなので末尾 ... なし |

### Wardrobe ページの Wear Now

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kWearNow | Wardrobe ページ下部（右列の下）の全幅ボタン / Wardrobe の Apply ポップアップの確定ボタン（シチュエーション提案形の単独衣装では Yes） / Save ページ Create New Outfit・Update Existing Outfit タブのアイテム一覧の下のチェックボックス | Wear Now | — | ボタン名・チェック名。短く。プレイヤー・NPC のみ：グループではボタンが kApplyToActor「Apply to {0}」、ポップアップが kApply、チェックが kApplyNow。ボタンはラベルの前に着衣アイコン。チェックは Save only のウィンドウでは出ず、Update タブで着ている衣装ならオンで灰色。チェックの (?) は kApplyNowHelp 系 |
| kWearNowTip | ↑のボタンのツールチップ（衣装1つ、対象が近くにいるとき） | Have {0} wear {1} now. | — | {0} = 対象名（プレイヤーも名前）、{1} = 選んだ衣装名。全文。灰色時は理由（kNoLoadedPiece / kWornAlready）に替わる |
| kWearNowAwayTip | 同（NPC が近くにいない＝3D 未読込のとき） | {0} is not nearby.⏎ They will change into {1} when you next meet. | — | {0} = NPC 名、{1} = 衣装名。2行。行だけ書き、次に読み込まれてウィンドウが閉じているときに着替える |
| kWearNowBothTip | 同（ベースと重ね着を同時に選んだとき） | Have {0} wear {1} with {2} over it now. | — | {0} = 対象名、{1} = ベース衣装名、{2} = 重ね着用衣装名。全文。kWearNowTip と同形 |
| kWearNowBothAwayTip | 同（同時選択で、NPC が近くにいないとき） | {0} is not nearby.⏎ They will change into {1} with {2} over it when you next meet. | — | 値は kWearNowBothTip と同じ。2行。kWearNowAwayTip と同形 |
| kWardrobeApplyBoth | Wardrobe ページ下部の Apply to {グループ名} ボタンのツールチップ（対象がグループで、ベースと重ね着を同時に選んだとき） | Assign both outfits to {0}. | — | {0} = グループ名。全文。誰も着替えさせず、各衣装をそれぞれの行に入れる（Give は実物の譲渡に使うので Assign）。単独時は kWardrobeApplyFor / kWardrobeApplyGroup |

### Save ページの Wear Now 確認ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSaveAndWear | Save ページ Update Existing Outfit タブで Wear Now をオンにして更新したときの確認ポップアップ（シチュエーション提案形以外）の確定ボタン | Save and Wear | — | ボタン名。短く。プレイヤー・NPC のみ（グループは kSaveAndApply）。提案形のボタンは Yes。Cancel では何も保存しない。Create タブの同じ位置は kCreateAndWear |

### Wardrobe ページ右列のボタン

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kEditOutfit | Wardrobe ページ右列、アイテム件数行の下の中央のボタン（左端に Duplicate、右端に Remove のリンク） | Edit... | — | ボタン名。短く。Edit ページを開く（末尾 ...）。読み込まれたアイテムがない衣装では灰色（理由 kEditNoneLoaded） |
| kEditOutfitTip | ↑のツールチップ（押せるとき） | Edit the outfit itself.⏎ Changes affect everyone who uses it. | — | 2行。右列のチェック（対象だけに効く）との違いを示す。kItemsForHelp「Changes affect only {0}.」と対 |
| kEditNoneLoaded | ↑の灰色化の理由（ツールチップ） | None of this outfit's items are loaded. | — | 全文。kNoLoadedPiece「None of its items are loaded.」と同じく are |

### Edit ページの Revert Changes

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRevertChanges | Edit ページ、アイテム件数行の下の行の左端のリンク（Dress ページの Unequip All の位置） | Revert Changes | — | リンク名（戻る矢印アイコン付き）。短く。ページを開いてから変更がないとき灰色。確認ポップアップを開く（確認だけなので末尾 ... なし） |
| kRevertChangesTip | ↑のツールチップ | Undo every change made since you opened this page. | — | 全文。「this page」= Edit ページ |
| kRevertChangesTitle | Revert Changes の確認ポップアップのタイトル | Revert changes? | — | 見出し。リンク名 kRevertChanges と同じ語（こちらは文の大文字小文字） |
| kRevertChangesBody | ↑の本文 | {0} will return to how it was when you opened this page. | — | {0} = 衣装名（アイコン付き、ページを開いたときの名前とアイコン）。全文。名前・アイテム・アイコン・重ね着の設定・カテゴリーと並び順が戻る。戻る時点をツールチップ kRevertChangesTip と重ねて示す（直前の 1 手だけ戻すと読まれないように） |
| kRevert | ↑の確定ボタン | Revert | — | ボタン名。短く。Cancel と並ぶ |

## Wardrobe のカテゴリー（15 件）

<sub>The Wardrobe's categories (docs/outfit-categories.md): the outfit lists' headings, the Wardrobe page's Category field, the New category popup, the category editor and its Remove popup.</sub>

### Edit ページの Category 欄

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kCategoryLabel | Edit ページ、Name / Icon 欄の下の Category ドロップダウンのラベル | Category | — | ラベル（大文字で描画）。短く。選ぶとすぐ outfits.json に書く |
| kCategoryNone | ↑のドロップダウンの先頭の行 / カテゴリーなしの衣装での表示値 | None | — | 短く。「カテゴリーなし」の意。一覧の見出しでは同じ状態を kUncategorized と呼ぶ。カテゴリー名には使えない（表示どおりの文字列と比較、ASCII の大文字小文字は無視）ので訳語も予約名になる |
| kNewCategory | ↑のドロップダウンの最後の行 | New Category... | — | 行名。New category ポップアップを開き、Create でこの衣装を新カテゴリーに入れる（アイコンは衣装のアイコン、色なし）。名前の入力が要るので末尾 ...。kAddCategory と対 |

### Wardrobe ページ左列

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kAddCategory | Wardrobe ページ左列、衣装一覧の件数行の右端の ＋ リンク（スクロールの外） | Add Category... | — | リンク名。短く。New category ポップアップを開く（衣装は移さない。アイコンは先頭の armor_head）。末尾 ... |

### New category ポップアップ・カテゴリーエディタの名前欄

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kNameNewCategory | New category ポップアップの先頭文（タイトルバーなし） | Name the new category and choose its icon. | — | 全文。下に Name / Icon 欄、ボタン Create / Cancel。kNameNewChest「Name the new collection.」・kNameNewSituation と同形（こちらはアイコンにも触れる） |
| kCategoryNameHint | New category ポップアップ・カテゴリーエディタの名前欄のツールチップ（入力中以外でホバー） | Category Name | — | 短く。プレースホルダーは kNeedName。kOutfitName「Outfit Name」・kChestName と同形 |
| kCategoryIcon | ↑のアイコン欄のツールチップ | Category Icon | — | 短く。クリックで Choose icon（色なし、文字色で描画）。kOutfitIcon「Outfit Icon」と同形 |

### 衣装一覧の見出し

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kUncategorized | 衣装一覧（Wardrobe・Situations・Load ページ、Update Existing Outfit タブ）の最後の見出し：カテゴリーなしの衣装 | Uncategorized | — | 見出し。短く。カテゴリーが1つ以上あるときだけ見出しが出て、空でも出る（ドロップ先）。Edit・ドラッグ・削除なし。カテゴリー名には使えない（kCategoryNone と同じく予約名）。Category 欄では同じ状態を None と呼ぶ |

### カテゴリーエディタ（Wardrobe ページ右列）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kCategoryOutfitsCount | カテゴリーエディタ（見出しの Edit で右列に出る）の名前欄の下の件数行 | {0} outfits | — | {0} = そのカテゴリーの衣装数（0 と 2 以上。1 件は kCategoryOutfitsCountOne）。行の右端に Remove リンク。kOutfitsInWardrobe と同形 |
| kCategoryOutfitsCountOne | ↑の件数行（衣装が 1 件のとき） | {0} outfit | — | {0} = 1。kCategoryOutfitsCount と対 |

### Remove ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRemoveCategoryQuestion | カテゴリーエディタの Remove ポップアップの1行目 | Remove {0}? | — | {0} = カテゴリー名（アイコン付き）。全文。ボタン Remove / Cancel。kRemoveChest・kRemoveSituationQuestion・kRemoveGroupQuestion と同文 |
| kCategoryOutfitsUncategorized | ↑の2行目 | Its outfits will move to Uncategorized. | — | 全文。衣装は削除されず Uncategorized の見出しの下へ移る。「Uncategorized」は見出し kUncategorized と同じ語（訳も揃える） |

### 名前と書き込みの拒否

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kCategoryNameTaken | New category ポップアップ・カテゴリーエディタの名前欄の下の赤文字（入力中） / Create 灰色化の理由 / 書き込み拒否時のページの赤いエラー行 | A category named \"{0}\" already exists. | — | {0} = 入力した名前（引用符は文字列側）。全文。ASCII の大文字小文字は無視して比較。kOutfitNameTaken・kChestNameTaken・kGroupNameTaken と同形。エディタでは保存されず、離れると元の名前に戻る |
| kCategoryNameReserved | 同（None・Uncategorized と同じ名前を入力したとき） | \"{0}\" cannot be used as a category name. | — | {0} = 入力した名前。全文。予約名は kCategoryNone・kUncategorized の表示どおりの文字列。ほかの拒否文と同じく cannot |
| kCategoryNoLongerExists | ページの赤いエラー行（カテゴリーの名前・アイコンの保存、Remove、Category 欄での移動、見出しや衣装のドロップが、すでにないカテゴリーに当たったとき） | The category no longer exists. | — | 全文。kOutfitNoLongerExists・kChestNoLongerExists と同形。通常は起きない |

## Collections ページとコレクションの編集（1 件）

<sub>The Chests page, its New chest and Remove popups, and the chest editor.</sub>

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kCollectionColor | New collection ポップアップ・コレクション編集ページの名前欄左の色アイコンのツールチップ | Collection Color | — | ラベル・短く。クリックで色選択ポップアップ。kOutfitIcon「Outfit Icon」・kChestName「Collection Name」と同じ Title Case。作業ツリーのみ（未コミット） |

## Wardrobe の保管（本物のアイテム）（94 件）

<sub>The Wardrobe's storage of real items (docs/wardrobe-storage.md): the Wardrobe page's link, Manage Stored Items with its two tabs, and their HUD messages; then a save's note of what it stores ({0}: how many) and the popup before an update whose saved item differs from a piece's designated one; then the Dress page's item rows (§8.3): the Stored Items heading's help, the hover texts of their marks ({0}: the outfits) and why a row is greyed ({0}: who has it); then a save's note of the player's items it gives an NPC ({0}: how many, {1}: the NPC), the line of the last save's stored items ({0}: how many) with its Retrieve popup ({0}: the NPC whose items they were) and the popup that explains the storage once; then Manage Stored Items' table and its Take of worn items; then the Dress page's Recently Saved heading and its Clear (§8.5); last the Dress page's Variations heading and its help (§8.6). An error's {0} is the names of the items that did not move.</sub>

### Wardrobe ページの Manage Stored Items ボタン

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kManageStoredItems | Wardrobe ページ左列下部（衣装一覧の下、Wear Now と同じ高さ）のボタン | Manage Stored Items ({0}) | — | ボタン名。{0} = Wardrobe に保管中と貸出中のアイテムの個数（行数ではない）。列幅いっぱい。プレイヤーと 3D が読み込まれた NPC の窓だけ（グループ・Save only・遠くの NPC では出ない）。押すと Manage Stored Items ポップアップ（タイトルは Stored Items / Your Inventory のタブ） |
| kManageStoredItemsTip | ↑のツールチップ | Store items in the Wardrobe or take them out.⏎ Unlike outfits, stored items are specific to each save. | — | 2文、各行改行。1文目は Your Inventory タブの Store と Stored Items タブの Take に対応。2文目 = 保管品はセーブデータごと（衣装は全セーブ共通なのと対比） |

### Manage Stored Items

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kStoredItems | Manage Stored Items ポップアップの1つ目のタブ名（タイトル兼用、衣装棚アイコン付き） / Load ページ（Dress・Edit ページの Wardrobe... で開く）左列先頭の Stored Items 行と、選択時の右列の名前 / Dress・Edit ページのアイテム一覧で読み込んだ保管品の見出し | Stored Items | — | タブ名・見出し。短く。どこでも同じ語。Dress ページの見出しには (?)（kStoredItemsHelp）が付く。kYourInventory と対のタブ |
| kYourInventory | Manage Stored Items ポップアップの2つ目のタブ名（リュックアイコン付き） | Your Inventory | — | タブ名。短く。NPC の窓でもプレイヤーの所持品のうち保管できるものを一覧。Dress ページの見出し kGroupPlayerInventory「{0}'s Inventory」とは別語 |
| kStoredItemCount | Manage Stored Items・Retrieve Items ポップアップの行名 / Dress・Edit ページのアイテム行名、Store which item? の行 / 下部の kept 行（kKeptLog）のツールチップの名前 | {0} ({1}) | — | {0} = アイテム名（プレイヤーが付けた名前があればそれ）、{1} = 個数。同じ値のアイテムが2個以上のときだけ（1個なら名前のみ）。ゲームのインベントリの「名前 (数)」に倣う |
| kNoStoredItems | Manage Stored Items の Stored Items タブで一覧が空のときの灰色の行 / Load ページの Stored Items 行と Add ボタンの灰色化の理由（ホバー） | No items are stored. | — | 全文。Load ページでは保管中も貸出中もないとき |
| kStoredItemsFarAway | Load ページ（Dress・Edit ページから）の Stored Items 行と Add ボタンの灰色化の理由（ホバー） | Move closer to {0} to access stored items. | — | {0} = NPC 名。全文。3D が読み込まれていない NPC の窓（ターゲット切替で遠くの NPC を選んだとき）だけ。kNoStoredItems より優先 |
| kStorageSelected | Manage Stored Items の検索欄の下の件数行 / Retrieve Items ポップアップの件数行 | {0} selected | — | 断片（件数表示）。{0} = チェックした行数。Manage Stored Items で検索・フィルタがチェック済みの行を隠しているときは kStorageSelectedHidden「{0} selected ({1} hidden)」に替わる |
| kTake | Manage Stored Items の Stored Items タブ下部のボタン / その中の NPC が着ている品の Take の確認ポップアップのボタン / Dress ページ・Wardrobe ページ（アイテムドロップダウン）の Take {0} from {1}? ポップアップのボタン | Take | — | ボタン名。短く。Done または Back と並ぶ。Manage Stored Items ではチェックなしで灰色（kNeedPiece）。Your Inventory タブでは同じ位置が Store（kStore） |
| kTakeTip | Manage Stored Items の Take ボタンのツールチップ | Move the selected items to your inventory.⏎ Items you already have stay with you. | — | 2文、各行改行。2行目 = プレイヤーに貸出中のアイテムは動かず、貸出扱いだけ終わる。灰色のときは kNeedPiece が代わりに出る。Store ボタンにはツールチップなし |
| kNoStorableItems | Manage Stored Items の Your Inventory タブで一覧が空のときの灰色の行 | No items can be stored. | — | 全文。kNoStoredItems と対 |
| kStorableItemsHelp | Manage Stored Items の Your Inventory タブ、タブの下・検索欄の上の説明行 | Only items used in outfits or collections can be stored here. | — | 全文。折り返しあり。Stored Items タブでは同じ位置に kStoredItemsTabHelp。「collections」= Collections ページ（kPageChests）のコレクション |
| kStoredItemsTabHelp | Manage Stored Items の Stored Items タブ、タブの下・検索欄の上の説明行 | Taking actual items does not remove their entries from saved outfits. | — | 全文。折り返しあり。kStorableItemsHelp と対。「actual items」= 保管している本物のアイテム、「entries」= 衣装に記録されたアイテム。Take で取り出しても衣装からは消えない |
| kPlainInWardrobe | Manage Stored Items の Your Inventory タブで灰色の行のホバー | The Wardrobe already has an unmodified version of this item. | — | 全文。灰色化の理由。「unmodified」= プレイヤーの付呪・鍛錬・改名がない品（同じ防具の無改造品は Wardrobe で1個まで）。kHudPlainKept の2文目と同文、kKeptLogTip はその複数形。言い方を揃える |
| kStore | Manage Stored Items の Your Inventory タブ下部のボタン / Wardrobe ページ詳細列のアイテムドロップダウン（フォロワーの NPC の窓）Available to Store 行右端のリンク / その Store which item? 確認のボタン | Store | — | ボタン名・リンク名。短く（リンクは小さいフォントで行の右端）。kTake と対。Manage Stored Items ではチェックなしで灰色（kNeedPiece）。確認では Cancel と並ぶ |
| kCouldNotStore | Manage Stored Items・各ページの赤いエラー行（Store、アイテムドロップダウンの Store、コレクションエディタを離れたとき、衣装の保存時） | Could not store {0}. | — | 全文。{0} = 移せなかったアイテム名（複数は kListSeparator「, 」で連結）。保存時は衣装の書き込みは済んでいる |
| kCouldNotTake | Manage Stored Items の赤いエラー行（Take） / ページの赤いエラー行（Retrieve Items の Retrieve） | Could not take {0}. | — | 全文。{0} = ↑と同じ。kCouldNotStore と対 |

### HUD メッセージ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudStored | HUD メッセージ（Save ページの保存・Dress ページの Update・Edit ページの Done、Manage Stored Items の Store、アイテムドロップダウンの Store、コレクションエディタを離れたとき） | Livery: stored {0} items in the Wardrobe. | — | 全文。{0} = Wardrobe に入った個数（2 以上。1 個は kHudStoredOne）。「Livery: 」接頭辞は HUD 共通。Show notifications オフでは出ない。HUD はウィンドウの下に隠れるため、保存時はウィンドウ側の kStoreLog 行が同じ数を示す |
| kHudStoredOne | ↑と同じ（1 個のとき） | Livery: stored {0} item in the Wardrobe. | — | {0} = 1。kHudStored と対 |
| kHudPlainKept | HUD メッセージ（↑と同じ場面で、プレイヤーの無改造品が上限で Wardrobe に入らなかったとき、1個ごと） | Livery: {0} stays in your inventory. The Wardrobe already has an unmodified version of this item. | — | 2文、改行なし（HUD 1行）。{0} = アイテム名。2文目は kPlainInWardrobe と同文。NPC のアイテムでは出ない。Show notifications オフでは出ない。ウィンドウ側は kKeptLog 行 |
| kHudTookStored | HUD メッセージ（Manage Stored Items の Take、Retrieve Items の Retrieve の後） | Livery: took {0} items from the Wardrobe. | — | 全文。{0} = 移した個数（2 以上。1 個は kHudTookStoredOne）。Show notifications オフでは出ない |
| kHudTookStoredOne | ↑と同じ（1 個のとき） | Livery: took {0} item from the Wardrobe. | — | {0} = 1。kHudTookStored と対 |
| kHudReturnedStored | HUD メッセージ（設定ページ（SKSE Menu Framework）の Release everyone、または Livery.ini の [Uninstall] ReleaseEveryone=1 でのロード時） | Livery: returned {0} stored items to you. | — | 全文。{0} = プレイヤーに戻した個数（2 以上。1 個は kHudReturnedStoredOne）。1 個以上のときだけ。ウィンドウのない操作なので Show notifications に関係なく出る |
| kHudReturnedStoredOne | ↑と同じ（1 個のとき） | Livery: returned {0} stored item to you. | — | {0} = 1。kHudReturnedStored と対 |

### 保存時の注記（Save ページ・Dress ページの Update ポップアップ）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kItemsWillBeStored | Save ページ（Create New Outfit / Update Existing Outfit タブ）下部ボタン列の上の注記行 / Dress ページの Update ポップアップ（Update {0}?）のボタンの上 | {0} items will be stored in the Wardrobe. | — | 全文。{0} = その保存で Wardrobe に入る個数（kHudStored と同じ数、2 以上。1 個は kItemsWillBeStoredOne）。0 なら行なし。着用中で貸出扱いになる品は数えず、下の kEquippedStoredLater 行が示す。ホバー（キーボードフォーカス時も）で kItemsWillBeStoredTip |
| kItemsWillBeStoredOne | ↑と同じ（1 個のとき） | {0} item will be stored in the Wardrobe. | — | {0} = 1。kItemsWillBeStored と対 |
| kItemsWillBeStoredTip | ↑のツールチップ | Use Manage Stored Items on the Wardrobe page to take items back. | — | 全文。kItemsWillBeStored 行と kEquippedStoredLater 行のツールチップ。「Manage Stored Items」はボタン名（kManageStoredItems の数字を除いた部分）、「Wardrobe」はページ名と一致させる |
| kEquippedStoredLater | Save ページ・Dress ページの Update ポップアップ、kItemsWillBeStored 行の下（保存で着用中の品が新たに貸出扱いになるとき。kItemsWillBeStored がなければその位置） | Equipped items stay on and will be stored at the next outfit change. | — | 全文。件数なし。kItemsWillBeStored の数に入らない着用中の品（プレイヤーの品、フォロワーの付呪・鍛錬品）があるとき。後で所持品から消えることを知らせる。NPC の無改造品は出さない。ホバーで kItemsWillBeStoredTip |

### Update Outfit ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kDesignationTitle | 衣装更新時のポップアップのタイトル（Save ページ Update Existing Outfit タブの確認の後 / Dress ページ Update ポップアップの後。保存するアイテムが衣装に登録済みの付呪品などと違うとき） | Update Outfit | — | 見出し（Title Case）。Missing items ポップアップの後に出る。ボタン Update（kUpdate）/ Back |
| kDesignationBody | ↑の本文 | Some items differ from those saved in this outfit.⏎ Choose which to use for this outfit. | — | 2文、各行改行。保存するアイテムが衣装に登録済みの品と付呪または名前で違うとき（鍛錬の差は除く）。Original / Current の意味は選択肢 kOriginalItem / kCurrentItem に任せる |
| kOriginalItem | ↑の一覧、アイテム名の見出しの下の選択肢1行目のラベル | Original | — | ラベル。短く（ラベル列の幅は Original と Current の長い方、その後にマーク、アイテム名）。衣装に登録済みのアイテム。初期選択。選択中は緑 |
| kCurrentItem | ↑の選択肢2行目のラベル | Current | — | ラベル。短く。今保存するアイテム。kOriginalItem と対 |

### Dress ページのアイテム行（Stored Items 見出し・マーク・灰色化の理由）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kStoredItemsHelp | Dress ページのアイテム一覧、読み込んだ Stored Items 見出しの (?) ツールチップ（Edit ページは kStoredItemsEditHelp） | Selected items are taken from the Wardrobe when you close Livery, switch targets, or apply an outfit.⏎ After each outfit change, unequipped items return to the Wardrobe. | — | 2文、各行改行。Dress ページのみ（Edit ページは kStoredItemsEditHelp）。フォロワーの NPC の窓では3行目に kKeptForPlayerRule が付く。1文目の3条件は kPlayerHelpMove と同じ列挙（switch targets = 見出しの対象ドロップダウンでの切り替え、グループも含む）。2文目 = 着替えの後、着ていない貸出品が戻る（手で脱いだだけでは戻らない） |
| kStoredItemsEditHelp | Edit ページのアイテム一覧、読み込んだ Stored Items 見出しの (?) ツールチップ | Add stored items to this outfit.⏎ They are taken out of the Wardrobe when worn. | — | 2文、各行改行。Edit ページのチェックは衣装への登録だけで品は動かない。着るとき（Done で着ている人が着替える、以後の着替え）に Wardrobe から出る。フォロワーの窓では3行目に kKeptForPlayerRule |
| kFromWardrobe | Dress・Edit ページのアイテム行（アイテムドロップダウン、Load ページの Stored Items 右列も）の塗りつぶした衣装棚マークのホバー | From the Wardrobe. | — | 全文。窓の相手に Wardrobe から貸出中のアイテム |
| kProvidedForOutfit | ↑の枠線だけの衣装棚マークのホバー | Provided for this outfit. | — | 全文。Livery が衣装のために足したコピー（相手自身のアイテムではない） |
| kWornBy | Dress・Edit ページの Stored Items 下の行（ほかの人に貸出中）の人物マークのホバー、灰色の行の理由、代役行の警告マークのホバー / アイテムドロップダウンの灰色項目 / Manage Stored Items の Stored Items タブの人物マークのホバー | Worn by {0}. | — | 全文。{0} = 着ている人の名前（記憶にない人は FormID）。Dress ページでは NPC の窓でプレイヤーへの貸出時にプレイヤーキャラの名前も入る。Manage Stored Items のプレイヤー分は kWornByYou。NPC の 3D がないときは次の行に kNotAvailableUntilNearby |
| kHeldBy | ↑と同じ（着ずに持っているとき） | Held by {0}. | — | 全文。{0} = ↑と同じ。kWornBy と対。Manage Stored Items のプレイヤー分は kInYourInventory。Manage Stored Items では Dress ページの未反映のチェックで外れる着用品もこちら |
| kNotWithInventoryOnly | Dress・Edit ページの Stored Items 下の行の灰色化理由（ホバー） / Load ページの Stored Items 右列の灰色の行 / アイテムドロップダウンの灰色項目 | Not available while \"Player equipment\" is set to \"Inventory only\". | — | 全文。プレイヤーの窓で設定 Player equipment が Inventory only のとき。設定名と値は引用符付きで、設定ページのラベル kSetPlayerEquipment と値 kSetInventoryOnly に一致させる |
| kNotForGroupMembers | ↑と同じ | Group members cannot use stored items. | — | 全文。窓の相手が Groups ページのグループのメンバーのとき |
| kOnlyFollowersTake | ↑と同じ | Only followers can use stored items. | — | 全文。窓の相手がフォロワーでない NPC のとき（NPC を選んでいることは画面で分かる） |
| kFollowersWearCopy | ↑と同じ（フォロワーの窓の無改造の保管品） | Followers wear copies of unmodified items instead. | — | 全文。無改造品（プレイヤーの付呪・鍛錬・改名なし）は NPC に貸さず、コピーを着せる。貸出中の行では kWornBy / kHeldBy の次の行に付く |

### 保存時の譲渡の注記

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kItemsWillBeGiven | Save ページ下部ボタン列の上 / Dress ページ Update ポップアップの、kItemsWillBeStored の次の行 | {0} of your items will be given to {1}. | — | 全文。{0} = 渡す個数（単数形なし）、{1} = NPC 名（名前の見た目で描画）。フォロワーでない NPC を保存で着替えさせ、プレイヤーの所持品から渡すときだけ。ホバーで kGiveItemsNotFollower「{0} is not your follower, so you may not get them back.」 |

### ページ下部の保存ログ行

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kStoreLog | Dress・Save・Wardrobe ページのボタン列の下の行 | {0} items stored in the Wardrobe. | — | 短文（be 動詞省略）。{0} = 直前の保存（またはコレクションエディタを離れたとき）で Wardrobe に入り、今も残る個数（2 以上。1 個は kStoreLogOne）。後ろにリンク Retrieve（kRetrieve）。ホバーでアイテム名一覧と kStoreLogTip。新しい保存で一瞬光る。ウィンドウを閉じると消える |
| kStoreLogOne | ↑と同じ（1 個のとき） | {0} item stored in the Wardrobe. | — | {0} = 1。kStoreLog と対 |
| kRetrieve | ↑の行末のインラインリンク（ダウンロードアイコン付き） / Retrieve Items ポップアップの確定ボタン | Retrieve | — | リンク名・ボタン名。短く。kStoreLogTip・kRetrieveTitle と同じ語。ポップアップではチェックなしで灰色（kNeedPiece）、Back と並ぶ |
| kStoreLogTip | ↑の行のツールチップ最終行（アイテム名一覧の後） | Use Retrieve to move these items to your inventory. | — | 全文。「Retrieve」はリンク名 kRetrieve と一致させる。「these items」= 上に並ぶアイテム（1 個でも読める） |
| kKeptLog | ↑と同じ位置（ログ行がないときに代わりに出る行） | {0} items kept in your inventory. | — | 短文（kStoreLog と同形）。{0} = 無改造品の上限で Wardrobe に入らず所持品に残ったプレイヤーのアイテム数（2 以上。1 個は kKeptLogOne）（保存・Store・アイテムドロップダウンの Store・コレクションエディタ）。リンクなし。ホバーで名前一覧（同じ名前は kStoredItemCount で個数付き）と kKeptLogTip |
| kKeptLogOne | ↑と同じ（1 個のとき） | {0} item kept in your inventory. | — | {0} = 1。kKeptLog と対。ツールチップの最終行は kPlainInWardrobe |
| kKeptLogTip | ↑の行のツールチップ最終行 | The Wardrobe already has unmodified versions of these items. | — | 全文。kPlainInWardrobe の複数形（1 個のときは kPlainInWardrobe を出す）。kHudPlainKept の2文目とも言い方を揃える |

### Retrieve Items ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRetrieveTitle | 保存ログ行の Retrieve で開くポップアップのタイトル | Retrieve Items | — | 見出し（Title Case）。ボタン Retrieve / Back |
| kRetrieveHelp | ↑のタイトル下の説明行 | Select the items to move to your inventory. | — | 全文。続いて件数行 kStorageSelected、一覧。プレイヤーの行は最初からチェック済み、NPC の行は未チェック |
| kRetrieveYourItems | ↑の一覧の見出し（プレイヤーのアイテム） | Your Items | — | 見出し。短く。一覧に NPC のアイテムがあるときだけ見出しが出る。kRetrieveNpcItems と対 |
| kRetrieveNpcItems | ↑の一覧の見出し（NPC のアイテム） | {0}'s Items | — | 見出し。{0} = 保存した NPC の名前（名前がなければ kNpc「NPC」）。所有格。Dress ページの kGroupPlayerInventory「{0}'s Inventory」と同じ形 |

### 保管の説明ポップアップ（初回のみ）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kStorageIntroTitle | 初めて保存でアイテムが Wardrobe に入った後、一度だけ出るポップアップ（通常 Dress ページの上）のタイトル | Your Wardrobe now stores actual items | — | 見出し。文の形で句点なし（ほかのポップアップタイトルは Title Case）。本文 kStorageIntroBody（Inventory only 時は kStorageIntroInventoryOnly も）、OK ボタン。初めて保存で品が Wardrobe に入るか着用中の品が貸出扱いになったとき、またはコレクションエディタを離れて初めて品が入ったときに一度だけ出る（docs/wardrobe-storage.md §6.2）。出た時点で Livery.ini [Window] StorageExplained=1 が書かれ以後出ない |
| kStorageIntroBody | 初めてアイテムを Wardrobe に保管した保存の後に一度だけ出るポップアップの本文（見出し kStorageIntroTitle の下） | Items you add to outfits or collections are automatically stored in the Wardrobe.⏎ Use Retrieve at the bottom of the window to take back recently stored items, or Manage Stored Items on the Wardrobe page to access them all. | — | 全文2行。収納の完了時点は意識させず、衣装やコレクションへの登録で収納されるとまとめる。「Retrieve at the bottom of the window」= Dress・Save・Wardrobe ページのボタン列の下の kStoreLog 行のリンク、「Manage Stored Items on the Wardrobe page」= Wardrobe ページのボタン（kManageStoredItems）。ボタンは OK のみ（Enter・Escape も） |
| kStorageIntroInventoryOnly | ↑の本文の後の1行（設定 Player equipment が Inventory only のときだけ） | While \"Player equipment\" is set to \"Inventory only\", your own items stay in your inventory. | — | 全文。設定名と値は引用符付き（kNotWithInventoryOnly・kNotCarriedHint と同じ書き方） |


### Manage Stored Items の表

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kColumnEnchantment | Wardrobe ページ Manage Stored Items の表の列見出し（稲妻アイコン）のホバー文 / 表の上の Columns ドロップダウンの行 | Enchantment | — | 見出しはアイコンだけで、この語はホバーと Columns の行に出る。セルはエンチャントの印（ホバーでエンチャントの説明）。クリックで並べ替え。短く |
| kColumnImprovement | ↑の表の列見出し（ハンマーアイコン）のホバー文 / Columns ドロップダウンの行 | Improvement | — | 鍛錬の列。見出しはアイコンだけ。セルは鍛錬の印（ホバーで品質名、例 Fine）。短く |
| kColumnClass | ↑の表の列見出し / Columns ドロップダウンの行 | Class | — | 短く。値は kClassLight〜kClassJewelry。クリックで並べ替え |
| kColumnOutfits | ↑の表の列見出し / Columns ドロップダウンの行 / Filter by outfit ドロップダウン内の衣装群の灰色の小見出し | Outfits | — | 短く。セルはその品を使う衣装のアイコン（入りきらない分は kMoreIcons、ホバーで衣装名）。フィルタではコレクション群の小見出し kPageChests「Collections」と対 |
| kClassLight | ↑の表の Class 列のセルの値 | Light | — | 単語のみ。軽装（防具の種類から、ArmorInfo::ClassOf）。並び順 Light, Heavy, Clothing, Jewelry |
| kClassHeavy | ↑と同じ（Class 列の値） | Heavy | — | 単語のみ。重装 |
| kClassClothing | ↑と同じ（Class 列の値） | Clothing | — | 単語のみ。衣服（VendorItemClothing キーワードなど） |
| kClassJewelry | ↑と同じ（Class 列の値） | Jewelry | — | 単語のみ。装飾品（VendorItemJewelry キーワード、婚礼の花冠も）。米綴り。どれにも当たらない品は空欄 |
| kStorageColumns | ↑の表の上の小さいフォントの行、右端の Columns ドロップダウンの枠内の表示 | Columns | — | 常にこの語を表示（プレースホルダー扱い）。中身は表示する列（Name 以外）のチェック行。幅は行の 1/4、短く。選択は Livery.ini に残る |
| kFilterByOutfit | ↑の行の中央の Filter ドロップダウンの枠内のプレースホルダー | Filter | — | 何もチェックしていないときだけ表示。チェック中はその名前を kListSeparator で連結して表示。中身は衣装・No outfit・コレクションなので outfit を付けない。幅は行の約 1/3、短く |
| kNoOutfit | ↑の Filter ドロップダウンの行（衣装の後、Collections の前） | No outfit | — | どの衣装も使っていない品に絞る。そういう品があるときだけ出る。チェック時は枠内にも表示。kNotUsedInOutfit と対 |
| kStorageSelectedHidden | ↑の表の上の件数行（検索・フィルタで隠れたチェック行があるとき） | {0} selected ({1} hidden) | — | {0}=チェックした行数（隠れた分を含む）、{1}=そのうち隠れている行数。隠れた行がなければ kStorageSelected「{0} selected」。小さいフォント、書いたまま表示 |
| kMoreIcons | ↑の表の Outfits 列のセル、アイコンの後 | +{0} | — | {0}=入りきらなかった衣装の数。ごく短く。ホバーで全衣装名を1行ずつ |

### Manage Stored Items の行のマーク（ホバー文）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kWornByYou | Manage Stored Items の Stored Items タブ、プレイヤーに貸し出し中の品の行の名前の後の人型マークのホバー（着用中） | Worn by you. | — | 全文。kWornBy「Worn by {0}.」の主語がプレイヤーの形 |
| kInYourInventory | ↑の人型マークのホバー（着ていないとき） / Dress ページの指定アイテムの警告マークのホバー1行目（プレイヤーが持つが一覧に出ない品） / Wardrobe ページのアイテムのドロップダウン Available to Store の行のバックパックマークのホバー | In your inventory. | — | 全文。kHeldBy「Held by {0}.」の主語がプレイヤーの形。警告マークでは kSavedWith の次の行（Edit ページでは1行目） |
| kEnchantedByYou | エンチャントの印（稲妻）のホバー文の1行目（プレイヤーが付呪した品）。各ページのアイテム一覧、Dress ページのアイテム行、Manage Stored Items の Enchantment 列、アイテムのドロップダウン | Enchanted by you. | — | 全文。次の行にゲームのアイテムカードと同じエンチャントの説明（なければ名前、なければ kEnchanted） |
| kNotUsedInOutfit | Manage Stored Items の表（両タブ）の行の名前の後の切れたリンクのマークのホバー | Not used in any outfit. | — | 全文。どの衣装にも使われていない品（コレクションだけにある品も）。Filter の kNoOutfit と対 |

### Take の確認ポップアップと貸し出し中の品

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kTakeItemFrom | Manage Stored Items の Stored Items タブで Take（または行のダブルクリック）の対象に NPC が着ている貸し出し品があるときの確認ポップアップ（品ごとに1行） / Dress ページで NPC が着ている貸し出し品にチェックしたとき、アイテムのドロップダウン（Dress・Wardrobe ページ）で NPC だけが持つ種類を選んだときの確認ポップアップ（1行） | Take {0} from {1}? | — | {0}=アイテム名（前にその品のアイコン、名前の見た目で描画）、{1}=その品を持つ NPC の名前（名前の見た目で描画）。全文（疑問文）。見出しでなく本文。ほかの行はない。ボタン Take / Back |
| kNotAvailableUntilNearby | Manage Stored Items の Stored Items タブ・Dress ページの保管品の灰色の行（3D 未ロードの NPC に貸し出し中）の人型マーク・行のホバー / アイテムのドロップダウンの灰色の項目の理由 / 指定アイテムの警告マークのホバー | Not available until they are nearby. | — | 全文。常に kWornBy「Worn by {0}.」か kHeldBy「Held by {0}.」の次の行で、「they」はそこで名前の出た NPC |

### Dress ページの Recently Saved

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRecentlySaved | Dress ページのアイテム一覧の見出し（時計アイコン、Load で足した見出しの後） | Recently Saved | — | 見出し。最近保存した衣装（最大3つ）のアイテムを並べる。行がなければ出ない。ウィンドウを開いたときは閉じていて、保存で開く。右端に Clear リンク |
| kClearRecentTip | ↑の見出しの右端の Clear リンクのツールチップ | Clear the recently saved outfit history. | — | 全文。確認なしで履歴を消す。衣装やアイテムは変わらない。履歴はゲームを閉じるまで（セーブをまたぐ） |

### Dress ページの指定アイテムの警告

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSavedWith | Dress ページの取り込んだ衣装の見出しの下の行の警告マーク（文字色）のホバー1行目 | This outfit was saved with {0}. | — | {0}=衣装が指定した品の名前。全文。行はチェックで実際に着る品（本物の品の名前とマーク、コピーなら防具名）を見せ、この文が保存時の品を伝える。次の行に使われない理由（kWornBy / kHeldBy、kInYourInventory。見つからないときは行なし）、行に本物の品がないときは最後に kAnotherItemInstead か kCopyInstead。Recently Saved の行には出ない |
| kSavedItemNotFound | Edit ページの衣装の見出しの下の行（衣装が指定した品の名前を見せる）の警告マーク（文字色）のホバー1行目 / アイテムのドロップダウン（Dress・Wardrobe ページ）の灰色の項目の理由 | The item saved with this outfit could not be found. | — | 全文。衣装が指定した品が見つからないとき。ドロップダウンでは行（その場面）の指定の種類にも同じ文を使う。警告マークでは次の行に kAnotherItemInstead か kCopyInstead |
| kAnotherItemInstead | Dress・Edit ページの警告マークのホバーの最終行 | Another item will be worn instead. | — | 全文。Dress ページでは行に本物の品がなく、保管から貸し出される品を着るとき。Edit ページではその行の品を着るときも |
| kCopyInstead | ↑の警告マークのホバーの最終行 / Dress ページでアイテム行と並んで出る部位自身の行（コピー）のホバー | A copy will be worn instead. | — | 全文。代わりにコピーを着るとき |
| kStoredItemWorn | Dress・Edit ページでアイテム行と並んで出る部位自身の行のホバー | A stored item will be worn. | — | 全文。チェックすると保管から貸し出される品を着るとき。Dress ページでは着ている衣装かレイヤーの部位だけ、Edit ページではどの部位でも（それ以外は kCopyInstead） |

### Dress ページの Variations

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kVariations | Dress ページのアイテム一覧の最後の見出し（4つの点のアイコン、Recently Saved の後） | Variations | — | 見出し。チェック中の品の色違い・作り違いを並べる。(?) 付き。Edit ページ・Save only では出ない。短く |
| kVariationsHelp | ↑の見出しの (?) のホバー | Items similar to your selection, from your outfits and collections. | — | 1文。「your selection」= Dress ページでチェックした品。「collections」はコレクション（Collections ページ）の普通名詞で小文字 |

### アイテムのドロップダウン

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kUseOutfitDefault | アイテムのドロップダウン（Dress ページの着用中の衣装の行、Wardrobe ページの詳細列の行の右端の矢印で開く）の最初の項目 | Use Outfit Default ({0}) | — | 項目名、Title Case。その場面の行の指定をやめ、衣装の指定に従う。行の指定がないときにチェック。コレクションの行では出ない |
| kWearsUnenchanted | ↑の2番目の項目のツールチップ / コレクション編集・Dress ページのコレクションの行のドロップダウンの最初の項目のツールチップ | Wears an item you have not enchanted. | — | 全文。項目名は防具名そのもの（文言なし）。プレイヤーの付呪も名前もない種類（防具そのものの付呪は別）を選ぶ項目。続く項目は種類ごとの品名。【保留：今回の英文改修では見直していない】 |
| kAvailableToStore | ↑のドロップダウンの下部の小見出し（Wardrobe ページで、保管品を借りる NPC が対象のとき） | Available to Store | — | ラベル。ASCII 大文字で表示（AVAILABLE TO STORE）。下にプレイヤーの付呪・命名つきの品が灰色の行で並び、右端に Store リンク。短く |
| kNoUnenchantedAvailable | ↑の防具名の項目（kWearsUnenchanted の項目）の灰色化の理由（ツールチップ） | None available without a player enchantment. | — | 全文。対象がプレイヤーで Player equipment が Items and copies でなく、該当する品を持たないとき。NPC はコピーを着るので出ない。【保留：今回の英文改修では見直していない】 |
| kStoreWhichItem | ↑の Available to Store の行の Store を押し、プレイヤーが同じ種類の品を複数（鍛錬違い）持つときのポップアップの1行目 | Choose an item to store. | — | 全文。見出しでなく本文。下に品ごとの行（1つ選ぶ）、ボタン Store / Cancel |

### 取り込んだ衣装の Wear と Add（持っていない品）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOnlyAvailableEquipped | Dress ページの取り込んだ衣装の見出しの Wear リンクのツールチップの3行目（本物の品で埋まらない行があるとき） | Only available items will be equipped. | — | 全文。本物の品で埋まらない行があるときだけ。前に kResetTip「Equips {0} as saved in the Wardrobe.」、kResetTipAdded。コピーを作らない設定（Player equipment が Items and copies 以外）のプレイヤーで出る。kOnlyCarriedEquipped と同じ形 |
| kNoneAvailable | Dress ページの Add from Wardrobe... / Add from Collection... で開く Load ページの Add ボタンの灰色化の理由 | None of its items are available. | — | 全文。「its」= 選んだ衣装またはコレクション。本物の品で埋まる行が1つもないとき（コピーを作らない設定のプレイヤー）。kNoLoadedPiece「None of its items are loaded.」と同じ形 |

### プレイヤーの衣装のために残す品

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kReservedForYou | NPC（保管品を借りるフォロワー）のウィンドウの Dress ページで、プレイヤーの衣装用に残す保管品の行のホバー1行目 / Wardrobe ページのアイテムのドロップダウンの灰色の項目の理由1行目 | Reserved for your outfits. | — | 全文。次の行に kFollowersWontEquip。Dress ページの行は灰色にならず、チェックすれば渡せる |
| kFollowersWontEquip | ↑の2行目 | Followers won't automatically equip this item. | — | 全文。kKeptForPlayerRule と同じ語順（won't automatically equip） |
| kKeptForPlayerRule | Dress ページの Stored Items 見出しの (?) のホバーの3行目（保管品を借りる NPC が対象のとき） | Followers won't automatically equip the last item you need for an outfit. | — | 全文。前の2行は kStoredItemsHelp。プレイヤーの使用中の衣装に要る最後の1品はフォロワーの着替えで貸し出さない規則 |

## Situations ページ（2 件）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOutfitForActor | Situation List の衣装行をクリックすると右列に出る衣装詳細の、衣装名の下の行 | {0} outfit for {1} | — | {0} = シチュエーション名（アイコン付き、Default も）、{1} = 対象の名前（グループならグループ名）。断片。どちらも強調色 |
| kBackToOutfitList | ↑の衣装詳細の一番下のボタン | Back to Outfit List | — | ボタン名。衣装詳細を閉じて Outfit List に戻る（Escape も同じ）。Outfit List は kOutfitList と同じ語 |

## 設定ページ（SKSE Menu Framework）（4 件）

<sub>The settings page on SKSE Menu Framework, drawn in the framework's font (Settings.cpp draws it in English while that font lacks the language's letters). Its tooltips end in kSetDefault's line after a blank one. LanguageName is the language's name in English letters, for kSetFontHint, which is always shown in English.</sub>

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSetPlayerEquipment | Immersion: ドロップダウンの前のラベル | Player equipment | — | ラベル・短く。[Player] Equipment。3 択、既定 ActualItems。kNotCarriedHint・kOutfitNotCarriedHint・kOutfitNoneCarriedHint が \"Player equipment\" と引用するので一致させる |
| kSetItemsAndCopies | ↑ ドロップダウンの選択肢 | Items and copies | — | 短く。INI 値 ItemsAndCopies。kSetPlayerEquipmentTip の {0}。kNotCarriedHint などの \"Items and copies\" と一致させる |
| kSetActualItemsOnly | ↑ ドロップダウンの選択肢（既定） | Actual items only | — | 短く。INI 値 ActualItems。kSetPlayerEquipmentTip の {1} と Default 行の値 |
| kSetPlayerEquipmentTip | ↑ ドロップダウンのツールチップ | Where Livery gets the items you wear.⏎ {0}: Uses your inventory and the Wardrobe. Creates copies as needed.⏎ Not recommended if you want to preserve vanilla game balance.⏎ {1}: Uses your inventory and the Wardrobe. No copies.⏎ {2}: Uses only your inventory. Your items stay there when you save an outfit. | — | {0} = kSetItemsAndCopies、{1} = kSetActualItemsOnly、{2} = kSetInventoryOnly。5 行、選択肢の行は「選択肢名: 説明」（説明は大文字始まり、3 行目は {0} の補足）。コピーの有無、バランスへの影響、保存時に所持品が残ることを示す。Default 行（Actual items only）は設定ページが空行のあとに付ける。「Wardrobe」はタブ名 |

## 英文が変わった既存の文言（26 件）

日本語列は `Livery_JAPANESE.txt` の現状。行のないものは旧英文の訳を（旧訳）として示す。

| ID | 場面 | 旧 English | 新 English | 日本語 | 備考 |
|---|---|---|---|---|---|
| kNotCarriedHint | 薄い行のツールチップ：Dress・Edit ページのアイテム一覧、Save ページのアイテム一覧と Update タブの Current Items 列、Load ページの衣装・コレクション詳細、Wardrobe・Situations の衣装詳細 | This item isn't in your inventory.⏎ With \"Dress yourself from inventory only\" on, it won't be equipped. | This item is unavailable and won't be equipped.⏎ Your \"Player equipment\" setting does not allow copies. | （行なし。旧訳: このアイテムは所持品にありません。⏎ 「自分は所持品だけで着替える」がオンのときは装備されません。） | 全文 2 行。対象がプレイヤーで Player equipment が Items and copies 以外のときのみ。「unavailable」= 所持品にも、貸し出せる Wardrobe の品にもない（Actual items only では Wardrobe の無改造品は所持扱い）。Dress ページではその行は灰色化（チェック中を除く）。2 行目は設定名を引用符付きで kSetPlayerEquipment と一致させ、変更方法は設定ページに任せる |
| kPlayerHelpMove | Dress ページ（NPC 対象）の「{0}'s Inventory」小見出しの (?) ツールチップの 1〜2 行目（アイテムを移すとき） | Selected items move to {0} as you leave this page. | Selected items move to {0} when you close Livery, switch targets, or apply an outfit.⏎ Until then, you can change your mind. | 選んだアイテムは、このページを離れるときに{0}へ移ります。（旧英文の訳のまま残っている） | {0} = NPC 名。全文 2 行。3D が読み込まれた NPC のとき（遠くの NPC・グループ対象では kPlayerHelpCopy）。続けて kPlayerHelpNotListed(Favorites)、kPlayerHelpNoCopies。「switch targets」= 見出しの対象ドロップダウンでの切り替え。「apply an outfit」= チェックが反映される保存（Create and Wear、Wear Now 付きの更新、着用中の衣装の Update / Update Existing、その衣装の Edit ページの Done） |
| kApplyAs | Wardrobe ページ Wear Now の Apply ポップアップの質問（ベース衣装を Default に入れ、Default に別の衣装があるとき） | Apply {0} as {1}'s {2}? | Set {0} as {1}'s {2} outfit? | （行なし。旧訳: {0}を{1}の{2}として適用しますか?） | {0} = 衣装名（アイコン付き）、{1} = キャラクター名（プレイヤーも名前）、{2} = 行の名前（Default のほか、今着ているシチュエーションの行）。全文。Wear Now が Default の変更を伴うことを示す。次の行に kThisReplaces。ボタン Wear Now / Cancel。プレイヤー・NPC のみ（グループは kApplyAsGroup） |
| kApplyAsCreate | 同（Save ページ Create New Outfit タブで Wear Now オンの Create：衣装を先に作る） | Create {0}, then apply it as {1}'s {2}? | Create {0}, then set it as {1}'s {2} outfit? | （行なし。旧訳: {0}を作成し、{1}の{2}として適用しますか?） | 値は kApplyAs と同じ（{0} = 新しい衣装名）。ボタン Create and Wear / Cancel |
| kApplyAsEdits | 同（Save ページ Update Existing Outfit タブで Wear Now オンの更新：変更を先に保存） | Save changes and apply {0} as {1}'s {2}? | Save changes and set {0} as {1}'s {2} outfit? | （行なし。旧訳: 変更を保存し、{0}を{1}の{2}として適用しますか?） | 値は kApplyAs と同じ（{0} = タブに入力した名前）。下に変更行（kReplaceItems、kNewName）。ボタン Save and Wear / Cancel |
| kOutfitNotCarriedHint | Situations・Wardrobe ページの衣装行（衣装一覧、Situation List の衣装行）の黄ドットのツールチップ | Some items in this outfit aren't in your inventory.⏎ With \"Dress yourself from inventory only\" on, they won't be equipped. | Some items in this outfit are unavailable and won't be equipped.⏎ Your \"Player equipment\" setting does not allow copies. | （行なし。旧訳: この衣装には所持品にないアイテムがあります。⏎ 「自分は所持品だけで着替える」がオンのときは装備されません。） | 全文 2 行。対象がプレイヤーで Player equipment が Items and copies 以外のときのみ。一部のアイテムが使えないとき（Situation List の行ではその行で外すアイテムを除いて数える）。2 行目は kNotCarriedHint と同じ |
| kOutfitNoneCarriedHint | ↑同、薄くなった行全体のツールチップ | None of this outfit's items are in your inventory.⏎ With \"Dress yourself from inventory only\" on, nothing will be equipped. | None of this outfit's items are available.⏎ Your \"Player equipment\" setting does not allow copies. | （行なし。旧訳: この衣装のアイテムは所持品に一つもありません。⏎ 「自分は所持品だけで着替える」がオンのときは何も装備されません。） | 全文 2 行。条件は↑と同じ。どのアイテムも使えないとき（ほかのマークの上では出ない）。2 行目は kNotCarriedHint と同じ |
| kSetInventoryOnly | Player equipment ドロップダウンの選択肢 | Dress yourself from inventory only | Inventory only | （行なし。旧訳: 自分は所持品だけで着替える） | 短く。INI 値 InventoryOnly。kSetPlayerEquipmentTip の {2}。旧チェックボックス「Dress yourself from inventory only」から選択肢名に変わった |
| kNoLoadedPiece | 衣装・コレクションの行と Load ページの Add などの灰色化の理由（読み込まれたアイテムがないとき） | None of its items is loaded. | None of its items are loaded. | 読み込まれているアイテムがありません。 | 全文。複数の品を指すので are（kEditNoneLoaded・kNoneAvailable と揃える） |
| kItemsSelected | Dress・Save ページのアイテム一覧、Wardrobe ページ右列の件数行 | {0} of {1} items selected | {0} of {1} selected | {1}個中{0}個を選択 | 断片。{0} = チェックした数、{1} = 一覧の数。真上に Items のラベルがあるので名詞を省く（1 件でも読める） |
| kReplaceItems | Save ページ Update タブの確認ポップアップの1行目 | Replace {0}'s {1} items with the {2} selected items? | Replace the items in {0} with the selected items? | {0}のアイテム{1}個を、選んだアイテム{2}個に置き換えますか? | {0} = 衣装名（アイコン付き）。全文。件数を外した（1 件の分岐を避ける）。旧訳の {1}・{2} は英文にないので、訳し直すまで英語が出る |
| kApplyNowHelp | Save ページ Create タブの Wear Now チェックの (?) のツールチップ | Wear the new outfit as soon as it is saved.⏎ ⏎ Off: only save it. | Wear the new outfit immediately. | 保存した衣装をすぐに着る⏎ ⏎ オフ: 保存するだけ | 全文。Off: 行なし（チェックと Create の組み合わせで分かる）。グループ対象は kApplyNowGroupHelp |
| kWardrobeApplyFor | Wardrobe ページ下部の Apply to {グループ名} ボタンのツールチップ（シチュエーションの行に入れるとき） | Dress {0} in this outfit for {1}. | Assign this outfit to {0} for {1}. | この衣装を{0}に{1}用として着せます。 | {0} = グループ名、{1} = シチュエーション名。全文。誰も着替えさせず行に入れるので Assign |
| kWardrobeApplyGroup | 同（Default の行に入れるとき） | Set this outfit as this group's default outfit. | Assign this outfit to {0} as the default outfit. | この衣装をこのグループのデフォルトの衣装にします。 | {0} = グループ名。全文。kWardrobeApplyFor と同形 |
| kApplyAsGroup | Wardrobe ページ Apply の確認ポップアップの質問（対象がグループ、どの行でも） | Apply {0} as this group's {1}? | Set {0} as the {1} outfit for {2}? | {0}をこのグループの{1}として適用しますか? | {0} = 衣装名（アイコン付き）、{1} = 行の名前、{2} = グループ名。全文。グループ名の所有格を避ける。個人用 kApplyAs と同じ Set。グループが個人用の文に落ちる経路はなくなった |
| kApplyAsGroupCreate | 同（Save ページ Create タブで Apply Now オンの Create：衣装を先に作る） | Create {0}, then apply it as this group's {1}? | Create {0}, then set it as the {1} outfit for {2}? | {0}を作成し、このグループの{1}として適用しますか? | 値は kApplyAsGroup と同じ（{0} = 新しい衣装名） |
| kApplyAsGroupEdits | 同（Save ページ Update タブで Apply Now オンの更新：変更を先に保存） | Save changes and apply {0} as this group's {1}? | Save changes and set {0} as the {1} outfit for {2}? | 変更を保存し、{0}をこのグループの{1}として適用しますか? | 値は kApplyAsGroup と同じ（{0} = タブに入力した名前） |
| kHudSaved | HUD メッセージ（衣装の保存） | Livery: saved {0} ({1} items). | Livery: saved {0}. | Livery: {0}を保存しました（アイテム {1}個）。 | {0} = 衣装名。全文。件数を外した。旧訳の {1} は英文にないので、訳し直すまで英語が出る |
| kHudUpdated | HUD メッセージ（衣装の更新） | Livery: updated {0} ({1} items). | Livery: updated {0}. | Livery: {0}を更新しました（アイテム {1}個）。 | 同上 |
| kHudUpdatedUnloaded | HUD メッセージ（更新、読み込まれていないアイテムを残したとき） | Livery: updated {0} ({1} items); kept {2} missing items. | Livery: updated {0}; items not loaded were kept. | Livery: {0}を更新しました（アイテム {1}個）。見つからないアイテム {2}個は残しました。 | {0} = 衣装名。全文。件数を外した。旧訳の {1}・{2} は英文にない |
| kHudUpdatedRenamed | HUD メッセージ（改名して更新） | Livery: updated {0}, renamed from {3} ({1} items). | Livery: updated {0}, renamed from {3}. | Livery: {3}を{0}に改名して更新しました（アイテム {1}個）。 | {0} = 新しい名前、{3} = 元の名前。全文。件数を外した |
| kHudUpdatedRenamedUnloaded | HUD メッセージ（改名して更新、読み込まれていないアイテムを残したとき） | Livery: updated {0}, renamed from {3} ({1} items); kept {2} missing items. | Livery: updated {0}, renamed from {3}; items not loaded were kept. | Livery: {3}を{0}に改名して更新しました（アイテム {1}個）。見つからないアイテム {2}個は残しました。 | 値は ↑と同じ。全文。件数を外した |
| kRestorePresetsHelp | Situations ページ Restore Presets ポップアップの説明 | Brings the preset situations back as installed: a removed one returns, empty, and a renamed or edited one gets its name and conditions back.⏎ Unequip weapons is turned off.⏎ Situation order and outfit assignments stay the same. | Brings the preset situations back as installed: a removed one returns, empty, and a renamed or edited one gets its name and conditions back.⏎ \"Unequip weapons\" is turned off.⏎ Situation order and outfit assignments stay the same. | プリセットのシチュエーションをインストール時の状態に戻します。削除したものは空の状態で戻り、名前や条件を変えたものは元の名前と条件に戻ります。⏎ 「武器を外す」はオフになります。⏎ シチュエーションの並び順と衣装の割り当ては変わりません。 | 全文 3 行。2 行目の設定名に引用符を付けた（訳は既に「」付き） |
| kTipInCombatNotAllowed | Situation List の戦闘中の行のツールチップ（Allow during combat がオフ） | Fighting.⏎ ⏎ Never holds while Allow during combat is off. | Fighting.⏎ ⏎ Never holds while \"Allow during combat\" is off. | 戦闘している状態です。⏎ ⏎ 「戦闘中も適用」がオフの間は該当しません。 | 2 行（空行あり）。設定名に引用符を付けた（訳は既に「」付き） |
| kSituationListHelp | Situation List の (?) のツールチップ | Each situation lists the outfits {0} can wear in it.⏎ The lowest applicable situation takes priority. Otherwise, the default outfit is worn. | Each situation lists the outfits {0} can wear in it.⏎ The lowest applicable situation takes priority. Otherwise, the default outfit is worn.⏎ Click an outfit to choose which of its items are worn in that situation. | 各シチュエーションには、そこで{0}が着られる衣装が並びます。⏎ 当てはまるシチュエーションのうち、一番下のものが優先されます。どれも当てはまらなければ、デフォルトの衣装を着ます。 | {0} = 対象の名前。全文 3 行。3 行目を足した。後ろに kSituationListHelpDrag が続くことがある |
| kOutfitListHelp | Situations ページの Outfit List の (?) のツールチップ | Drag an outfit onto a situation to add it, or between outfits to set its position.⏎ Drag it to another situation to move it, or back here to remove it.⏎ Click an outfit to preview it, or its arrow to see its items. | Drag an outfit onto a situation to add it.⏎ Drag it to another situation to move it, or back here to remove it.⏎ Click an outfit to preview it. | 衣装をシチュエーションにドラッグすると追加され、衣装の間にドラッグすると位置が決まります。⏎ 別のシチュエーションにドラッグすると移動し、ここに戻すと外れます。⏎ 衣装をクリックするとプレビューされ、矢印をクリックするとアイテムを確認できます。 | 全文 3 行。並び順と矢印の説明を外した（行の矢印は廃止） |

## 既存の件数の単数形（新設）（9 件）

<sub>Singular sentences for counts that existed in 1.3.1, shown when the count is 1 (an ID ending in One).</sub>

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOutfitsInWardrobeOne | 衣装一覧の下の件数行（衣装が 1 件のとき） | {0} outfit in the Wardrobe | — | {0} = 1。複数形 kOutfitsInWardrobe の既存訳: ワードローブの衣装 {0}件 |
| kItemsCountOne | 衣装詳細・Load ページ・コレクションエディタの件数行（1 個のとき） | {0} item | — | {0} = 1。複数形 kItemsCount の既存訳: アイテム {0}個 |
| kChestsCountOne | Collections ページの件数行（1 件のとき） | {0} collection | — | {0} = 1。複数形 kChestsCount の既存訳: コレクション {0}件 |
| kHolderLineOne | Remove situation ポップアップのキャラクターごとの行（衣装 1 件のとき） | {0}: {1} outfit | — | {0} = キャラクター名、{1} = 1。複数形 kHolderLine の既存訳: {0}: 衣装{1}件 |
| kGroupWornByOne | Groups ページの着用人数の行（1 人のとき） | Worn by {0} NPC | — | {0} = 1。複数形 kGroupWornBy の既存訳: {0}人の NPC が着用中 |
| kHudMovedOne | HUD メッセージ（プレイヤーから NPC に 1 個移したとき） | Livery: moved {0} item from you to {2}. | — | {0} = 1、{2} = NPC 名（{1} はない：訳にも入れない）。複数形 kHudMoved の既存訳: Livery: アイテム {1}個中{0}個をあなたから{2}に移しました。 |
| kHudRemovedOutfitFromOne | HUD メッセージ（衣装を削除し、1 人から外したとき） | Livery: removed \"{0}\"; cleared from {1} character. | — | {0} = 衣装名、{1} = 1。複数形 kHudRemovedOutfitFrom の既存訳: Livery: 「{0}」を削除し、{1}人のキャラクターから外しました。 |
| kHudRemovedSituationFromOne | HUD メッセージ（シチュエーションを削除し、1 人から外したとき） | Livery: removed the situation \"{0}\"; cleared from {1} character. | — | {0} = シチュエーション名、{1} = 1。複数形 kHudRemovedSituationFrom の既存訳: Livery: シチュエーション「{0}」を削除し、{1}人のキャラクターから外しました。 |
| kHudReleasedOne | HUD メッセージ（Release everyone で 1 人を対象外にしたとき） | Livery: released {0} character. | — | {0} = 1。複数形 kHudReleased の既存訳: Livery: {0}人のキャラクターを対象外にしました。 |
