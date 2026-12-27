# Livery UI 文言一覧

`src/Strings.h` の 977 件。英語は `Strings.h`、日本語は `Livery_JAPANESE.txt` の現行。
場面: その文言を表示する部品。「↑の」は直前の行を指す。⏎ は改行（`\n`）。

## 共通（ページ名、ボタン、灰色化の理由）

<sub>Words the window uses on several pages: page names, buttons, reasons a button is greyed.</sub>

### ページ名（タブ）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kPageDress | ウィンドウ上部のタブ名 | Dress | 着替え | 短く。Chests ページ副題の {0}、Groups ページの Dress ボタンにも同じ語 |
| kPageWardrobe | ウィンドウ上部のタブ名 / Wardrobe ページ見出し | Wardrobe | ワードローブ | 短く |
| kPageSituations | ウィンドウ上部のタブ名 | Situations | シチュエーション | 短く |
| kPageGroups | ウィンドウ上部のタブ名 / Groups ページ見出し | Groups | グループ | 短く |
| kPageChests | ウィンドウ上部のタブ名 / Chests ページ見出し | Chests | チェスト | 短く |
| kPageAppearance | ウィンドウ上部のタブ名 / Appearance ページ見出し / 設定ページ（SKSE Menu Framework）の節見出し | Appearance | 外観 | 短く |

### 共通ボタン

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kApply | Dress ページ下部の Apply ボタン / Wardrobe の Apply ポップアップの確定ボタン / Dress ページ離脱時アラートの Apply ボタン | Apply | 適用 | ボタン名。Dress ページでは「Apply Only」「Apply as Default」「Create and Apply」「Save and Apply」と並ぶ語 |
| kBack | 各ページ・ポップアップの Back ボタン（Load ページ、Edit ページ、チェストエディタ、Save ページ、Situations の衣装ビュー、未保存アラート、持っていないアイテムのポップアップ） | Back | 戻る | ボタン名。Escape 相当 |
| kCancel | 各ポップアップの Cancel ボタン | Cancel | キャンセル | ボタン名。Escape 相当 |
| kConfirm | Save ページ Update タブの確認ポップアップ / Wardrobe の Save ポップアップ（外す項目なし）の確定ボタン | Confirm | 確定 | ボタン名 |
| kCreate | Save ページ Create タブの Create ボタン / New chest・New group・New situation ポップアップの Create ボタン | Create | 作成 | ボタン名。Enter でも押せる |
| kRestore | Dress ページ Restore Outfit ポップアップ / Appearance の Restore Original Palette ポップアップ / Situations・Groups の Restore Presets ポップアップの確定ボタン | Restore | 元に戻す | ボタン名 |
| kUpdate | Dress ページ Apply ポップアップ（着用中の衣装を更新）の確定ボタン / Save ページ Update タブで衣装未選択時のボタン名 | Update | 更新 | 衣装選択後は kUpdateOutfit「Update {0}」に替わる |
| kSaveChanges | Wardrobe ページ離脱時の未保存アラートのボタン | Save Changes | 変更を保存 | ボタン名。Discard Changes / Back と並ぶ |
| kDiscardChanges | Wardrobe ページ未保存アラート / Dress ページ「Apply your changes?」アラートのボタン | Discard Changes | 変更を破棄 | ボタン名。Save Changes または Apply、Back と並ぶ |
| kApplying | Dress ページ下部ボタン列の下の灰色の状態表示 | Applying... | 適用中... | 処理中のみ表示 |
| kSaving | Save ページ下部ボタン列の下の灰色の状態表示 | Saving... | 保存中... | 処理中のみ表示 |

### 見出し・入力欄

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kEditHeading | Edit ページ（Wardrobe のアイテム編集）見出し / チェストエディタ見出し / Situations の Edit situation ポップアップ見出し | Edit {0} | {0}を編集 | {0} = 衣装名・チェスト名・シチュエーション名（アイコン付きで描画） |
| kQuotedName | HUD メッセージや Apply as Default のツールチップ中の衣装名 / Edit ページの持っていないアイテムの小見出し（複数名を kListSeparator で連結） | \"{0}\" | 「{0}」 | {0} = 衣装名。文の一部として他の文字列に埋め込まれる |
| kNewName | Save ページ Update タブの確認ポップアップ / Wardrobe の Save・Apply ポップアップの変更一覧の1行 | New name: {0} | 新しい名前: {0} | {0} = 新しい衣装名（アイコン付き）。名前を変えたときのみ |
| kOutfitIcon | Save ページ Create タブ / Wardrobe ページの衣装アイコン欄のツールチップ | Outfit Icon | 衣装のアイコン |  |
| kOutfitName | Save ページ Create・Update タブ / Wardrobe ページの名前欄のホバー説明 | Outfit Name | 衣装の名前 | 入力欄のプレースホルダーは kNeedName |
| kColumnName | アイテム一覧の列見出し / 衣装一覧の列見出し（並べ替え可） | Name | 名前 | 短く |
| kColumnType | アイテム一覧の列見出し（並べ替え可） | Type | 種類 | 短く。列幅の基準 |
| kColumnSlot | アイテム一覧の列見出し（並べ替え可） | Slot | 部位 | 短く。Slot 列は設定で表示 |

### 灰色化の理由

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kNeedName | 名前欄のプレースホルダー（衣装・チェスト・グループ・シチュエーション） / Create・Save ボタン灰色化の理由 / 書き込み拒否の赤いエラー文 | Enter a name. | 名前を入力してください。 | 全文 |
| kNeedPiece | Dress ページ Apply・Save to Wardrobe... / Save ページ Create 灰色化の理由 | Select at least one item. | アイテムを1つ以上選んでください。 | 全文 |
| kNeedOutfit | Load ページ Load / Save ページ Update タブ / Wardrobe ページ Save・Apply・Remove 灰色化の理由 | Select an outfit. | 衣装を選んでください。 | 全文 |
| kNeedChest | Load ページ（チェスト一覧表示時）Load・Add 灰色化の理由 | Select a chest. | チェストを選んでください。 | 全文 |
| kNoOutfits | Dress・Edit ページの Add from Wardrobe... リンク / チェストエディタの Wardrobe... リンク / Save ページ Update タブ 灰色化の理由 | No outfits in the Wardrobe. | ワードローブに衣装がありません。 | 全文。「Wardrobe」はタブ名 |
| kNoLoadedPiece | Load ページ Load / Wardrobe の Apply / チェストエディタ Dress with Chest... 灰色化の理由 / 衣装行のツールチップ / 読み込み失敗のエラー文 | None of its items is loaded. | 読み込まれているアイテムがありません。 | 全文。「its」= 衣装またはチェスト |
| kNoChests | Dress ページ Add from Chest... リンク灰色化の理由 / Chests ページ・Load ページのチェスト一覧が空のときの行 | No chests yet. | チェストはまだありません。 | 全文 |
| kNoChanges | Wardrobe ページ Save ボタン / 未保存アラートの Save Changes 灰色化の理由 | No changes to save. | 保存する変更はありません。 | 全文 |
| kWornAlready | Wardrobe ページ Apply to {name} ボタン灰色化の理由 | Already worn as is. | すでにこのとおりに着ています。 | 全文 |
| kNotCarriedHint | Dress・Edit・Save ページのアイテム一覧の薄い行、Wardrobe・Situations の衣装詳細の薄い行のツールチップ | This item isn't in your inventory.⏎ With \"Dress yourself from inventory only\" on, it won't be equipped. | このアイテムは所持品にありません。⏎ 「自分は所持品だけで着替える」がオンのときは装備されません。 | 2行。「Dress yourself from inventory only」は設定ページのラベルと一致させる |

### 名前の代わりに使う語句

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOutfitGone | HUD メッセージ / Apply as Default ツールチップ / 「This replaces {0}.」の {0} として、削除済み衣装の名前の代わり | an outfit no longer in the Wardrobe | ワードローブから消えた衣装 | 断片。文中に名詞句として入る |
| kOutfitOver | HUD メッセージ / Dress・Load ページの要約見出しの衣装名部分 | {0} over {1} | {1}の上に{0} | {0} = 重ね着用衣装名、{1} = 下の衣装名（kQuotedName や kOwnClothes〜、見出しでは素の名前）。名詞句の断片 |
| kOwnClothesTheir | HUD メッセージの kOutfitOver の {1}（NPC） | their own clothes | 自分の服 | 断片。名詞句 |
| kOwnClothesYour | HUD メッセージの kOutfitOver の {1}（プレイヤー） | your own clothes | 自分の服 | 断片。名詞句 |
| kItemsNotSaved | Apply as Default ツールチップの「replacing {2}」 / 「This replaces {0}.」の {0} として、保存衣装でない着用品の名前の代わり | items that are not a saved outfit | 保存された衣装ではないアイテム | 断片。名詞句 |

### 副題

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kChestsSubtitle | Chests ページ見出しの副題 | Items in a chest can be loaded on the {0} page. | チェストのアイテムは{0}ページで読み込めます。 | {0} = kPageDress（アイコン付き）。全文 |
| kAppearanceSubtitle | Appearance ページ見出しの副題 | Other settings are in Livery.ini or on the SKSE Menu Framework page. | ほかの設定は Livery.ini か SKSE Menu Framework のページにあります。 | 全文。「Livery.ini」「SKSE Menu Framework」は固有名 |

### その他の共通ボタン

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOk | Wardrobe の持っていないアイテムのポップアップ / アイコン選択ポップアップの確定ボタン | OK | OK | ボタン名 |
| kYes | Wardrobe の Apply ポップアップ（シチュエーション提案）の確定ボタン / 設定ページの各確認ポップアップのボタン | Yes | はい | ボタン名。No（kNo）と対 |
| kRemove | Wardrobe・Chests エディタ・Groups ページ右端のリンク / Remove ポップアップ（衣装・チェスト・グループ・シチュエーション）の確定ボタン / 条件欄の削除リンク | Remove | 削除 | ボタン名・リンク名 |
| kSave | Wardrobe ページ衣装詳細の Save ボタン / Save ポップアップ（外す項目あり）の Save ボタン | Save | 保存 | ボタン名。Apply to {name} と並ぶ |
| kEdit | Wardrobe ページ衣装詳細の Edit リンク / Situations ページのシチュエーション見出し右端の Edit リンク | Edit | 編集 | リンク名。短く |
| kListSeparator | 名前を列挙するときの区切り（HUD、ツールチップ、条件の値、Used by の行） | ,  | 、 | 区切り文字のみ |

## Dress ページ

<sub>The Dress page: its title, item list, Live Preview and its buttons and popups.</sub>

### Dress ページの見出しとアイテム一覧

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kDressFor | Dress ページの見出し（対象ドロップダウン） | Dress {0} | {0}の着替え | {0} キャラクター名（グループ対象ではグループ名、アイコン付き）。Situations ページでは kSituationalOutfits に替わる |
| kGroupWornOutfit | Dress ページのアイテム一覧の小見出し | Outfit (\"{0}\") | 衣装（「{0}」） | {0} 着ている衣装名。Livery の衣装のアイテム群の上 |
| kGroupWornLayer | ↑同（重ね着衣装の群） | Layered Outfit (\"{0}\") | 重ね着用衣装（「{0}」） | {0} 重ね着衣装名 |
| kGroupNotInWardrobe | ↑同（ワードローブに無い衣装の群） | Outfit (Not in Wardrobe) | 衣装（ワードローブ外） | 保存されていない衣装として着せているアイテム |
| kGroupUnmanaged | ↑同（Livery 管理外の装備の群） | Outfit (Unmanaged) | 衣装（管理外） |  |
| kGroupInventory | ↑同（所持品の群、持ち主名なし） | Inventory | 所持品 |  |
| kGroupPlayerInventory | ↑同（所持品の群、持ち主名あり） | {0}'s Inventory | {0}の所持品 | {0} 持ち主名（プレイヤー名、グループ対象では表示中の NPC 名）。プレイヤー所持品の群では末尾に (?) が付く |
| kPlayer | プレイヤー名が取れないときの代替名 / Situations ページの条件行の対象ドロップダウンの選択肢 | Player | プレイヤー | kGroupPlayerInventory の {0}。条件行ではキャラ名と並ぶ短い選択肢 |
| kPlayerHelpMove | 「{0}'s Inventory」小見出しの (?) ツールチップ 1 行目（移動設定） | \"Apply\" moves the selected items from your inventory to {0}. | 「適用」で、選んだアイテムがあなたの所持品から{0}に移ります。 | {0} キャラクター名。2 行目に kPlayerHelpNotListed(Favorites) が続く |
| kPlayerHelpCopy | ↑同（複製設定） | \"Apply\" gives {0} a new copy of each selected item; yours stay with you. | 「適用」で、選んだアイテムの新しい複製を{0}に渡します。あなたの分は手元に残ります。 | {0} キャラクター名 |
| kPlayerHelpNotListed | ↑ツールチップの 2 行目 | Quest items are not listed. | クエストアイテムは一覧に出ません。 | 単独の文 |
| kPlayerHelpNotListedFavorites | ↑同（お気に入り保護オン） | Quest items and your favorites are not listed. | クエストアイテムとお気に入りは一覧に出ません。 |  |
| kItemsSelected | Dress ページ / Wardrobe 詳細 / Save ページのアイテム一覧下の件数行 | {0} of {1} items selected | {1}個中{0}個を選択 | {0} 選択数、{1} 表示数。Wardrobe では kItemsSelectedUnloaded と対 |

### 一覧下のリンク

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kAddFrom | 件数行の下のリンクの先頭語（Dress ページ・チェスト編集ページ） | Add from | 追加: | 断片。直後にアイコンと kAddFromWardrobe / kAddFromChest が続き「Add from [icon] Wardrobe...」の 1 行になる |
| kAddFromWardrobe | ↑のリンク本体（Load ページへ） | Wardrobe... | ワードローブ... | 断片（kAddFrom の後）。末尾 ... |
| kAddFromChest | ↑のリンク本体（チェスト選択へ） | Chest... | チェスト... | 断片（kAddFrom の後）。末尾 ... |
| kAddFromWardrobeTip | Dress ページの Wardrobe... リンクのツールチップ | Add items from an outfit in the Wardrobe. | ワードローブの衣装からアイテムを追加します。 |  |
| kAddFromChestTip | Dress ページの Chest... リンクのツールチップ | Add items from a collection. | コレクションからアイテムを追加します。 |  |
| kAddToChestFromWardrobeTip | チェスト編集ページの Wardrobe... リンクのツールチップ | Choose an outfit from the Wardrobe and put its items in the chest. | ワードローブから衣装を選び、そのアイテムをチェストに入れます。 |  |
| kAddToChestFromChestTip | チェスト編集ページの Chest... リンクのツールチップ | Put another chest's items in this chest. | 別のチェストのアイテムをこのチェストに入れます。 | 「another」= 編集中以外のチェスト |

### Restore Outfit と Live Preview

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRestoreOutfit | Dress ページ Live Preview 行の右端のリンク | Restore Outfit | 元の衣装に戻す | Livery が着せている間のみ表示。ポップアップのボタンは kRestore |
| kRestoreOutfitHelp | ↑の (?) ツールチップ（NPC） | Takes Livery's outfit off {0} and forgets their situational outfits.⏎ Items moved from your inventory stay with them. | {0}から Livery の衣装を外し、シチュエーションごとの衣装も忘れます。⏎ あなたの所持品から移したアイテムは{0}の手元に残ります。 | {0} NPC 名。2 行 |
| kRestoreOutfitHelpYou | ↑の (?) ツールチップ（プレイヤー） | Stops Livery from dressing you and forgets your situational outfits.⏎ You keep what you wear, except items Livery added. | Livery による着替えをやめ、シチュエーションごとの衣装も忘れます。⏎ 今の装備はそのままです（Livery が追加したアイテムを除く）。 | 2 行 |
| kClearGroupOutfits | Dress ページ Live Preview 行の右端のリンク（グループ対象、Restore Outfit の位置） | Clear Group Outfits | グループの衣装をクリア | どの行にも衣装がなければ灰色化 |
| kClearOutfitsOf | ↑の確認ポップアップの 1 行目 | Clear outfits of {0}? | {0}の衣装をクリアしますか? | {0} グループ名（Groups アイコン付き） |
| kClearEveryOutfit | ↑の 2 行目 | Every outfit is taken off this group's situations. | このグループのすべてのシチュエーションから衣装を外します。 |  |
| kClearMembersGoBack | ↑の 3 行目 | Its members go back to their own clothes. | メンバーは自分の服に戻ります。 |  |
| kClear | ↑のボタン | Clear | クリア | もう一方は kCancel |
| kDiscardGroupHowTo | Dress ページ「Discard your changes?」アラート（グループ対象）の 2 行目 | To apply your changes to the group, save them to the {0} and assign the outfit in {1}. | 変更をグループに適用するには、{0}に保存し、{1}で衣装を割り当ててください。 | {0} Wardrobe、{1} Situations（各タブのアイコン付き）。1 行目は kDiscardGroupTarget |
| kLivePreview | Dress ページ（Edit ページも）のチェックボックスのラベル | Live Preview | ライブプレビュー | 他の文で Live Preview と大文字で言及される |
| kPreviewSummary | ↑の (?) ツールチップ 1 行目 | Keeps the game running and dresses the character in the selected items. | 着替えをリアルタイムに反映します | 続けて kPreviewCamera 以下が 1 行ずつ |
| kPreviewCamera | ↑ツールチップの操作一覧の見出し行 | Camera, with the cursor over the game: | カメラ（カーソルをLiveryウィンドウの外に置いて操作） |  |
| kPreviewLeftDrag | ↑ツールチップの行 | Left drag - turns around the character | 左ドラッグ: 回転 | 「操作 - 動作」の形。4 行で揃える |
| kPreviewRightDrag | ↑ツールチップの行 | Right drag - pans | 右ドラッグ: パン | 同上 |
| kPreviewWheel | ↑ツールチップの行 | Mouse wheel - zooms | マウスホイール: ズーム | 同上 |
| kPreviewMove | ↑ツールチップの行 | W / A / S / D - moves (hold Shift for half speed) | W/A/S/D: 移動（Shiftで減速） | 同上 |
| kPreviewOn | 遠くの対象・グループ対象時、Live Preview の下のチェックボックス | Preview on {0} | {0}でプレビュー | {0} 視界内の NPC 名 |
| kPreviewOnTip | ↑のツールチップ | Keeps the game running and shows the selected items on {0} instead.⏎ {0} gets their own outfit back afterward. | ゲームを止めずに、選んだアイテムを代わりに{0}に着せます。⏎ 終了後、{0}は元の服装に戻ります。 | {0} 視界内の NPC 名（2 回）。2 行 |

### 下部ボタン

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSaveToWardrobe | Dress ページ下部のボタン | Save to Wardrobe... | ワードローブに保存... | 末尾 ...（Save ページへ） |
| kSaveToWardrobeTooltip | ↑のツールチップ | Save the selected items as a new outfit, or into an existing one. | 選んだアイテムを新しい衣装として、または既存の衣装に保存します。 |  |
| kApplyTooltip | Dress ページ下部 Apply ボタンのツールチップ | Dress {0} in the selected items. | 選んだアイテムを{0}に着せます。 | {0} キャラクター名。プレイヤー所持品のアイテムを含むと Move / Copy 版に替わる |
| kApplyTooltipMove | ↑同（移動設定） | Dress {0} in the selected items.⏎ Items from your inventory move to {0}. | 選んだアイテムを{0}に着せます。⏎ あなたの所持品のアイテムは{0}に移ります。 | {0} キャラクター名（2 回）。2 行 |
| kApplyTooltipCopy | ↑同（複製設定） | Dress {0} in the selected items.⏎ {0} gets a new copy of each item from your inventory; yours stay with you. | 選んだアイテムを{0}に着せます。⏎ あなたの所持品のアイテムは新しい複製を{0}に渡し、あなたの分は手元に残ります。 | {0} キャラクター名（2 回）。2 行 |
| kApplyTooltipGroup | ↑同（グループ対象） | Set the selected items as this group's default outfit.⏎ Items that are not a saved outfit are saved to the Wardrobe first. | 選んだアイテムをこのグループのデフォルトの衣装にします。⏎ 保存済みの衣装でない場合は、先にワードローブへ保存します。 | 2 行 |

### Apply 時の更新確認ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kUpdateWithSelected | Dress ページで Apply したときのポップアップ本文 1 行目（保存済み衣装を着ているとき） | Update {0} with the selected items? | {0}を選んだアイテムで更新しますか? | {0} 衣装名（アイコン付き）。ボタン Update / Apply Only / Cancel |
| kWornForSituation | ↑の 2 行目（シチュエーション用に着ているとき） | This is {0}'s {1} outfit. | これは{0}の{1}用の衣装です。 | {0} キャラクター名、{1} シチュエーション名 |
| kApplyOnly | ↑ポップアップのボタン | Apply Only | 適用のみ | (?) 付き |
| kApplyOnlyHelp | ↑の (?) ツールチップ 1 行目 | Sets the selected items as {0}'s default outfit without adding them to the Wardrobe. | 選んだアイテムをワードローブに加えずに、{0}のデフォルトの衣装にします。 | {0} キャラクター名 |
| kApplyOnlyHelpSituations | ↑の 2 行目（シチュエーション衣装があるとき） | The new default outfit takes effect when no situational outfit applies. | 新しいデフォルトの衣装は、どのシチュエーションにも当てはまらないときに着ます。 |  |

### Restore ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRestoreOriginalOutfit | Restore Outfit のポップアップ本文 1 行目（NPC） | Restore {0}'s original outfit? | {0}を元の衣装に戻しますか? | {0} NPC 名。ボタン Restore / Cancel |
| kSituationalOutfitsCleared | ↑の 2 行目 | Their situational outfits are cleared too. | シチュエーションごとの衣装も忘れます。 |  |
| kStopDressingYou | 同ポップアップの 1 行目（プレイヤー） | Stop Livery from dressing you? | Livery による着替えをやめますか? |  |
| kYourSituationalOutfitsCleared | ↑の 2 行目 | Your situational outfits are cleared too. | シチュエーションごとの衣装も忘れます。 |  |

### 変更の適用アラート

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kApplyYourChanges | Dress ページを離れるときのアラート本文 | Apply your changes? | 変更を適用しますか? | 下に Removed / Added の一覧。ボタン Apply / Discard Changes / Back |
| kChangesRemoved | ↑の小見出し（外すアイテム一覧） | Removed | 外す装備 | 短いラベル |
| kChangesAdded | ↑の小見出し（付けるアイテム一覧） | Added | 付ける装備 | 短いラベル |
| kApplyToActor | Wardrobe ページ下部の Apply ボタン / Wardrobe の Save ポップアップの Apply ボタン | Apply to {0} | {0}に適用 | {0} キャラクター名。ボタンなので短く |

## Save ページ

<sub>The Save page: its Create and Update tabs and the Update tab's popup.</sub>

### Save ページのタブ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kCreateNewOutfit | Save ページのタブ名（見出しタブ） | Create New Outfit | 新しい衣装を作る | 短く。ページ幅の基準 |
| kUpdateExistingOutfit | Save ページのタブ名（見出しタブ） | Update Existing Outfit | 既存の衣装を更新 | 短く |
| kCreateAndApply | Save ページ Create タブのボタン / その Apply ポップアップの確定ボタン | Create and Apply | 作成して適用 | ボタン名。Create の隣 |
| kUpdateOutfit | Save ページ Update タブで衣装選択後のボタン名 | Update {0} | {0}を更新 | {0} = 衣装名。ボタン名 |
| kCurrentItems | Save ページ Update タブ中央列の小見出し | Current Items | 今のアイテム | 短く |
| kNewItems | Save ページ Update タブ右列の小見出し | New Items | 新しいアイテム | 短く |
| kSelectOutfitToUpdate | Save ページ Update タブ中央列、衣装未選択時のラベル | Select an outfit to update | 更新する衣装を選んでください |  |

### Update タブの確認ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kReplaceItems | Update タブの確認ポップアップの本文（1行目） | Replace {0}'s {1} items with the {2} selected items? | {0}のアイテム{1}個を、選んだアイテム{2}個に置き換えますか? | {0} = 衣装名（アイコン付き）、{1} = 今のアイテム数、{2} = 選んだアイテム数 |
| kUnloadedItemsStay | Update タブの確認ポップアップ / Wardrobe の Save・Apply ポップアップの変更一覧の灰色の補足行 | {0} items from unloaded plugins stay in it. | 読み込まれていないプラグインのアイテム{0}個はそのまま残ります。 | {0} = 未読込プラグインのアイテム数 |

## Appearance ページ

<sub>The Appearance page.</sub>

### Appearance ページ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kWindowSkin | Appearance ページのドロップダウンのラベル / 設定ページの同じドロップダウン横のラベル | Window skin | ウィンドウのスキン | 短く |
| kRestoreOriginalPalette | Appearance ページ、Window skin 行右端のリンク | Restore Original Palette | パレットを元に戻す | 編集済みパレットのときのみ。設定ページは kSetRestorePalette |
| kRestoreOriginalPaletteTooltip | ↑のツールチップ / 設定ページの Restore palette ボタンのツールチップ | Writes the palette file back as Livery ships it. | パレットファイルを Livery の配布時の内容に戻します。 |  |
| kRestorePaletteQuestion | Restore Original Palette ポップアップの本文（ウィンドウ・設定ページ共通） | Restore {0}.ini to its original state? Your changes will be lost. | {0}.ini を元の内容に戻しますか? 変更は失われます。 | {0} = パレットファイル名（拡張子なし、例 Edge）。「{0}.ini」と続く |
| kPlayMenuSounds | Appearance ページのチェックボックス / 設定ページのチェックボックス | Play menu sounds | 効果音 | 短く |
| kPlayMenuSoundsTooltip | ↑のツールチップ | Plays the game's menu sounds for clicks in Livery. | Livery でクリックしたときに、ゲームのメニューの効果音を鳴らします。 | 設定ページでは後ろに「Default: On」行が付く |

## アウトフィット一覧と詳細、Load ページ

<sub>The outfit lists (their search, header and counts), an outfit's details and the Load page.</sub>

### 衣装一覧

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSearchOutfits | 衣装一覧（Wardrobe・Load・Update タブ・Situations）の検索欄のプレースホルダー | Search by outfit name | 衣装の名前で検索 | 短く |
| kSortByIcon | 衣装一覧のアイコン列見出しのツールチップ | Sort by icon | アイコンで並べ替え |  |
| kNoOutfitMatches | 検索で衣装一覧が空のときの行 | No outfit matches. | 一致する衣装はありません。 | 全文 |
| kOutfitsInWardrobe | 衣装一覧の下の件数行（全件表示時） | {0} outfits in the Wardrobe | ワードローブの衣装 {0}件 | {0} = 衣装数 |
| kOutfitsShown | 衣装一覧の下の件数行（検索で絞ったとき） | {0} of {1} outfits | 衣装 {1}件中{0}件 | {0} = 表示数、{1} = 総数 |
| kItemsCount | 衣装詳細・Update タブ・チェストエディタのアイテム一覧の件数行 | {0} items | アイテム {0}個 | {0} = アイテム数 |
| kItemsCountUnloaded | ↑の未読込アイテムがあるときの件数行 | {0} items, {1} not loaded | アイテム {0}個（うち{1}個は読み込まれていません） | {0} = アイテム数（未読込込み）、{1} = 未読込数 |

### Load ページ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kLoad | Load ページ下部の確定ボタン | Load | 読み込む | ボタン名。チェストエディタから開いたときは kAdd |
| kAdd | Load ページ（チェストエディタから）の確定ボタン / Add Location・Add Spell ポップアップの確定ボタン | Add | 追加 | ボタン名 |
| kSelectChest | Load ページ（チェスト一覧）右列、未選択時のラベル | Select a chest | チェストを選んでください |  |
| kSelectOutfitToLoad | Load ページ右列、未選択時のラベル | Select an outfit to load | 読み込む衣装を選んでください |  |

### 衣装行のマーク

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kCurrentOutfit | 衣装一覧の行の着用マークのツールチップ | Current Outfit | 今の衣装 | 短く。Default と両方のときは2行で重ねて表示 |
| kDefaultOutfit | 衣装一覧の行のデフォルトマークのツールチップ | Default Outfit | デフォルトの衣装 | 短く |

## Wardrobe ページとそのポップアップ

<sub>The Wardrobe page, its popups and the Apply popup it shares with Create and Apply. An Apply question's values: {0} the outfit, {1} the situation (Offer) or the character (ApplyAs, ApplyFor), {2} the situation; "Create" and "Edits" forms save the outfit or the changes first.</sub>

### Wardrobe ページ 右カラム（編集フォーム）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSelectOutfitToEdit | Wardrobe ページ右カラムの案内文（衣装未選択時） | Select an outfit to edit | 編集する衣装を選んでください | 全文。ボタン付きの Save/Apply は非表示のときに出る。 |
| kItemsSelectedUnloaded | Wardrobe ページ右カラムの件数行 | {0} of {1} items selected, {2} not loaded | {1}個中{0}個を選択（{2}個は読み込まれていません） | {0} チェックした数、{1} 衣装のアイテム総数、{2} 読み込まれていない数。未読み込みが 0 のときは kItemsSelected（Dress）が出る。 |

### 未保存の変更のアラート・破棄確認

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kUnsavedChangesTo | Wardrobe ページを離れるときの未保存アラートの1行目 | Unsaved changes to {0}. | {0}に保存していない変更があります。 | {0} 衣装名（アイコン付き）。続けて変更一覧行（kItemsChange 等）、ボタン Save Changes / Discard Changes / Back。 |

### Wardrobe ページ Apply ボタン

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kWardrobeApplyOffer | Wardrobe ページ Apply ボタンのツールチップ（提案形） | Dress {0} in this outfit as their {1} outfit, or make it their default outfit. | この衣装を{0}に{1}用の衣装として着せるか、デフォルトの衣装にします。 | {0} キャラクター名、{1} 今別の衣装を着ているシチュエーション名。全文。 |
| kWardrobeApplyDefault | 同（Default に直接適用するとき） | Dress {0} in this outfit as their default outfit. | この衣装を{0}にデフォルトの衣装として着せます。 | {0} キャラクター名。 |
| kWardrobeApplyFor | 同（シチュエーションに直接適用するとき） | Dress {0} in this outfit for {1}. | この衣装を{0}に{1}用として着せます。 | {0} キャラクター名、{1} シチュエーション名。 |
| kWardrobeApplyGroup | 同（対象がグループのとき） | Set this outfit as this group's default outfit. | この衣装をこのグループのデフォルトの衣装にします。 | 全文。 |
| kChangesLost | 別の衣装を選んだときの破棄確認ポップアップの本文1行目 | Changes to {0} will be lost. | {0}への変更は失われます。 | {0} 衣装名。続けて変更一覧行。ポップアップのタイトル "Discard changes?" はコード内の固定英語。 |
| kDiscardEdits | ↑のボタン（破棄） | Discard changes | 変更を破棄 | kDiscardChanges（Discard Changes）とは別の文字列。 |
| kKeepEditing | ↑のボタン（取りやめ） | Keep editing | 編集を続ける |  |
| kItemsChange | 変更一覧の行（未保存アラート / 破棄確認 / Save・Apply ポップアップ共通） | Items: {0} to {1} | アイテム: {0}個 → {1}個 | {0} 変更前のアイテム数、{1} 変更後の数。1行で独立。同列に kNewName、kUnloadedItemsStay が並ぶ。 |
| kIconChanged | 変更一覧の行（アイコンを変えたとき） | Icon: changed | アイコン: 変更あり | kItemsChange と同じ "ラベル: 値" の形。 |
| kLayerOn | 変更一覧の行（重ね着をオンにしたとき） | Layered outfit: on | 重ね着: オン | kLayerTick のラベル + ": on"。 |
| kLayerOff | 変更一覧の行（重ね着をオフにしたとき） | Layered outfit: off | 重ね着: オフ | kLayerTick のラベル + ": off"。 |
| kLayerTick | Wardrobe ページ右カラムのチェックボックス（名前欄の下） | Layered outfit | 重ね着 | kLayerOn/kLayerOff、kLayerIconTip と同じ語を使う。 |
| kLayerTickHelp | ↑の (?) ツールチップ | Wear this outfit over the current one instead of replacing it.⏎ For example, a hood and cloak for the Cold situation. | 衣装を置き換えず、その上に重ねて装備します。⏎ 例: 寒冷地シチュエーションにフードとマントの重ね着用衣装を登録する | 2文、各行改行。Cold は kPresetCold の名前と一致させる。 |
| kLayerIconTip | 衣装名の前の重ね着アイコンのツールチップ（各リスト・見出し・小見出し） | Layered outfit | 重ね着用衣装 | 一語ラベル。英語は kLayerTick と同じ。 |
| kKeepBeneathOn | 変更一覧の行 | Keep items beneath: on | 元の装備を優先: オン | kKeepBeneathTick のラベル + ": on"。 |
| kKeepBeneathOff | 変更一覧の行 | Keep items beneath: off | 元の装備を優先: オフ | kKeepBeneathTick のラベル + ": off"。重ね着をオフにしたときも出る。 |
| kKeepBeneathTick | Wardrobe ページ右カラムのチェックボックス（重ね着オンのときだけ表示） | Keep items beneath | 元の装備を優先 | kKeepBeneathOn/Off と同じ語。 |
| kKeepBeneathTickHelp | ↑の (?) ツールチップ | When items occupy the same body slots:⏎ On: Keep the items beneath and skip those in this outfit.⏎ Off: Equip the items in this outfit, replacing those beneath. | 装備部位が重複する場合:⏎ オン: 元の装備を維持し、この衣装の装備を無視します。⏎ オフ: 元の装備を、この衣装の装備で置き換えます。 | 3行、On:/Off: の行。 |

### Save ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRemoveItemsTitle | Wardrobe ページ Save ポップアップのタイトル（チェックを外したアイテムが衣装から外れるとき） | Remove items from the outfit? | 衣装からアイテムを外しますか? |  |
| kUnselectedRemoved | ↑の本文1行目 | These unselected items will be removed from {0}: | 選んでいない次のアイテムが{0}から外れます: | {0} 衣装名。コロンの後にアイテム名の箇条書き、その後に変更一覧行。 |
| kKeepItemsHint | ↑の本文の最終行 | To keep these items in the outfit, choose {0} instead. | これらのアイテムを衣装に残すには、代わりに「{0}」を選んでください。 | {0} ボタン名 "Apply to <キャラクター名>"（kApplyToActor）。ボタン Save / Apply to X / Cancel。 |
| kSaveChangesTo | Save ポップアップの本文1行目（外れるアイテムがないとき） | Save your changes to {0}? | {0}への変更を保存しますか? | {0} 衣装名。続けて変更一覧行。ボタン Confirm / Cancel。 |

### Apply ポップアップ（Save ページの Create and Apply と共用）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSaveAndApply | Apply ポップアップ（直接適用形）のボタン（未保存の編集があるとき） | Save and Apply | 保存して適用 | 通常は Apply（kApply）。 |
| kSavedFirstHelp | Apply as Default の (?) ツールチップの末尾 | Your changes are saved first. | 変更は先に保存されます。 | kAsDefaultHelp 系の後に改行で付く1文。 |
| kOfferMake | ↑に続く質問（通常衣装、Random オフ） | Make {0} their new {1} outfit? | {0}を新しい{1}用の衣装にしますか? | {0} 衣装名、{1} シチュエーション名。ボタン Yes / Apply as Default / Cancel。 |
| kOfferMakeCreate | 同（Create and Apply から: 衣装を先に作る） | Create {0}, then make it their new {1} outfit? | {0}を作成し、新しい{1}用の衣装にしますか? |  |
| kOfferMakeEdits | 同（未保存の編集を先に保存する） | Save changes and make {0} their new {1} outfit? | 変更を保存し、{0}を新しい{1}用の衣装にしますか? |  |
| kOfferSwitch | 同（Random オン、その衣装がすでに候補にある） | Switch to {0} for {1}? | {1}用の衣装を{0}に切り替えますか? | {0} 衣装名、{1} シチュエーション名。 |
| kOfferSwitchCreate | 同（Create and Apply から） | Create {0}, then switch to it for {1}? | {0}を作成し、{1}用の衣装をそれに切り替えますか? |  |
| kOfferSwitchEdits | 同（編集を先に保存） | Save changes and switch to {0} for {1}? | 変更を保存し、{1}用の衣装を{0}に切り替えますか? |  |
| kOfferAdd | 同（Random オン、候補にまだない） | Add {0} to their {1} outfits and dress them in it? | {0}を{1}用の衣装に加えて、着せますか? | {0} 衣装名、{1} シチュエーション名。 |
| kOfferAddCreate | 同（Create and Apply から） | Create {0}, add it to their {1} outfits, and dress them in it? | {0}を作成して{1}用の衣装に加え、着せますか? |  |
| kOfferAddEdits | 同（編集を先に保存） | Save changes, add {0} to their {1} outfits, and dress them in it? | 変更を保存し、{0}を{1}用の衣装に加えて、着せますか? |  |
| kOfferOver | 同（重ね着衣装、その行に重ね着がまだない）。直接適用形でも重ね着衣装ならこの文 | Wear {0} over their {1} outfit? | {0}を{1}用の衣装の上に重ねますか? | {0} 衣装名、{1} シチュエーション名（直接適用形では "Default" のこともある）。 |
| kOfferOverCreate | 同（Create and Apply から） | Create {0}, then wear it over their {1} outfit? | {0}を作成し、{1}用の衣装の上に重ねますか? |  |
| kOfferOverEdits | 同（編集を先に保存） | Save changes and wear {0} over their {1} outfit? | 変更を保存し、{0}を{1}用の衣装の上に重ねますか? |  |
| kOfferLayer | 同（重ね着衣装、行の重ね着を置き換える） | Make {0} their new {1} layer? | {0}を新しい{1}用の重ね着用衣装にしますか? | {0} 衣装名、{1} シチュエーション名。 |
| kOfferLayerCreate | 同（Create and Apply から） | Create {0}, then make it their new {1} layer? | {0}を作成し、新しい{1}用の重ね着用衣装にしますか? |  |
| kOfferLayerEdits | 同（編集を先に保存） | Save changes and make {0} their new {1} layer? | 変更を保存し、{0}を新しい{1}用の重ね着用衣装にしますか? |  |
| kApplyAs | Apply ポップアップ（直接適用形、Default 行）の質問 | Apply {0} as {1}'s {2}? | {0}を{1}の{2}として適用しますか? | {0} 衣装名、{1} キャラクター名、{2} 行名（Default = kPresetDefault）。ボタン Apply（または Save and Apply）/ Cancel。 |
| kApplyAsCreate | 同（Create and Apply から） | Create {0}, then apply it as {1}'s {2}? | {0}を作成し、{1}の{2}として適用しますか? |  |
| kApplyAsEdits | 同（編集を先に保存） | Save changes and apply {0} as {1}'s {2}? | 変更を保存し、{0}を{1}の{2}として適用しますか? |  |
| kApplyAsGroup | 同（対象がグループ） | Apply {0} as this group's {1}? | {0}をこのグループの{1}として適用しますか? | {0} 衣装名、{1} 行名 Default。 |
| kApplyAsGroupCreate | 同（Create and Apply から） | Create {0}, then apply it as this group's {1}? | {0}を作成し、このグループの{1}として適用しますか? |  |
| kApplyAsGroupEdits | 同（編集を先に保存） | Save changes and apply {0} as this group's {1}? | 変更を保存し、{0}をこのグループの{1}として適用しますか? |  |
| kApplyFor | Apply ポップアップ（直接適用形、シチュエーション行: 今その衣装をその行で着ている） | Apply {0} to {1} for {2}? | {0}を{2}用として{1}に適用しますか? | {0} 衣装名、{1} キャラクター名、{2} シチュエーション名。 |
| kApplyForCreate | 同（Create and Apply から） | Create {0}, then apply it to {1} for {2}? | {0}を作成し、{2}用として{1}に適用しますか? |  |
| kApplyForEdits | 同（編集を先に保存） | Save changes and apply {0} to {1} for {2}? | 変更を保存し、{0}を{2}用として{1}に適用しますか? |  |
| kWearingFor | Apply ポップアップ（提案形）の1行目 | {0} is wearing {1} for {2}. | {0}は{2}用に{1}を着ています。 | {0} キャラクター名、{1} 今着ている衣装名（アイコン付き。ワードローブ外なら衣装の呼び名）、{2} シチュエーション名。 |
| kWearingOneOf | 同（Random outfit がオンのとき） | {0} is wearing {1}, one of their {2} outfits. | {0}は{1}を着ています（{2}用の衣装の1つ）。 | 値は kWearingFor と同じ。 |
| kApplyAsDefault | Apply ポップアップ（提案形）のボタン（(?) 付き） | Apply as Default | デフォルトとして適用 | Yes と Cancel の間。 |
| kAsDefaultHelp | ↑の (?) ツールチップ | Sets \"{0}\" as {1}'s default outfit.⏎ Their current situational outfit stays equipped. | 「{0}」を{1}のデフォルトの衣装にします。⏎ 今着ているシチュエーションの衣装はそのままです。 | {0} 衣装名（引用符は文字列側）、{1} キャラクター名。2行。未保存時は末尾に kSavedFirstHelp が続く。 |
| kAsDefaultHelpReplacing | 同（Default にすでに衣装があるとき） | Sets \"{0}\" as {1}'s default outfit, replacing {2}.⏎ Their current situational outfit stays equipped. | {2}に代えて「{0}」を{1}のデフォルトの衣装にします。⏎ 今着ているシチュエーションの衣装はそのままです。 | {2} 今の Default の衣装名（"引用符付き" / kOutfitGone / kItemsNotSaved）。 |
| kAsDefaultLayerHelp | 同（重ね着衣装のとき） | Sets \"{0}\" as {1}'s default layer.⏎ It is worn wherever no situation has a layer of its own. | 「{0}」を{1}のデフォルトの重ね着用衣装にします。⏎ 独自の重ね着用衣装を持つシチュエーション以外で着ます。 | {0} 衣装名、{1} キャラクター名。 |
| kAsDefaultLayerHelpReplacing | 同（重ね着衣装、Default にすでに重ね着があるとき） | Sets \"{0}\" as {1}'s default layer, replacing {2}.⏎ It is worn wherever no situation has a layer of its own. | {2}に代えて「{0}」を{1}のデフォルトの重ね着用衣装にします。⏎ 独自の重ね着用衣装を持つシチュエーション以外で着ます。 | {2} 今の Default の重ね着衣装名。 |
| kThisReplaces | Apply ポップアップ（直接適用形、Default 行）の質問の次の行 | This replaces {0}. | {0}と入れ替わります。 | {0} Default が今持つ衣装名（アイコン付き）、または kItemsNotSaved / kOutfitGone の文言。 |

### Remove ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRemoveFromWardrobe | Wardrobe ページ Remove ポップアップの1行目 | Remove {0} from the Wardrobe? | {0}をワードローブから削除しますか? | {0} 衣装名。ボタン Remove / Cancel。 |
| kUsedBy | ↑の2行目（着せているキャラクターがいるとき）。Situations ページの Remove Situation ポップアップでも同じ | Used by: | 使っているキャラクター: | コロンの後にキャラクター名の箇条書き。 |
| kRemoveFallback | ↑の箇条書きの後の灰色文 | Situations using it fall back to the default outfit. Where it is the default outfit, its items stay as an outfit not in the Wardrobe. | これを使うシチュエーションはデフォルトの衣装に戻ります。この衣装がデフォルトに設定されている場合、未保存の衣装として残ります。 | 2文。 |

### 所持品にないアイテムの確認（Dress yourself from inventory only オン時）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kNotCarriedFrom | Wardrobe ページ Apply 前の確認ポップアップの1行目（プレイヤー対象） | You don't carry these items from {0}: | {0}の次のアイテムを持っていません: | {0} 衣装名。コロンの後にアイテム名の箇条書き。ボタン OK / Back。 |
| kOnlyCarriedEquipped | ↑の箇条書きの後の1行（一部は持っているとき） | Only carried items will be equipped. | 持っているアイテムだけを装備します。 |  |
| kCarryNone | ↑の OK ボタンの灰色化の理由（ツールチップ） | You carry none of these items. | これらのアイテムを1つも持っていません。 |  |

## Chests ページとチェストの編集

<sub>The Chests page, its New chest and Remove popups, and the chest editor.</sub>

### Chests ページ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kNoOtherChests | チェスト編集ページの Chest... リンクの灰色化理由 / 編集中以外のチェスト一覧の空行 | No other chests. | ほかのチェストはありません。 | kNoChests と対 |
| kChestsCount | Chests ページ・Load ページのチェスト一覧下の件数行 | {0} chests | チェスト {0}件 | {0} 件数 |
| kNameNewChest | New chest ポップアップの本文 | Name the new chest. | 新しいチェストの名前を入力してください。 | 下に名前入力欄 |
| kChestName | New chest ポップアップ・チェスト編集ページの名前欄のプレースホルダー | Chest Name | チェストの名前 | kOutfitName と対 |
| kCreateNewChest | Chests ページのリンク | Create New Chest... | 新しいチェストを作る... | 末尾 ...（ポップアップへ） |
| kSelectChestToOpen | Chests ページのチェスト一覧の上のラベル | Select a chest to open | 開くチェストを選んでください |  |

### チェスト編集ページ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kTakenOutOfChest | チェスト編集ページ左列の小見出し | Taken Out of Chest | チェストから出したもの | この編集でチェストから出したアイテムの群 |
| kNoItemsToPutIn | 左列の空行 | No items to put in. | 入れられるアイテムはありません。 |  |
| kEmpty | 右列（In Chest）の空行 | Empty. | 空です。 |  |
| kDressWithChest | チェスト編集ページ下部のボタン | Dress with Chest... | チェストで着替える... | 末尾 ...（Dress ページへ） |
| kNotWhileInventoryOnly | ↑の灰色化理由（ツールチップ） | Not available while \"Dress yourself from inventory only\" is on. | 「自分は所持品だけで着替える」がオンの間は使えません。 | 設定名「Dress yourself from inventory only」を引用 |
| kRemoveChest | Remove ポップアップの本文 | Remove {0}? | {0}を削除しますか? | {0} チェスト名（アイコン付き）。ボタン Remove / Cancel。kRemoveSituationQuestion と同文 |
| kChestItems | チェスト編集ページ左列の見出し | Items | アイテム | 短く |
| kInChest | チェスト編集ページ右列の見出し | In Chest | チェストの中 | 短く |

## Situations ページ

<sub>The Situations page: its list and outfit list, the Edit situation popup with its conditions, the New situation, Add location, Add spell, Remove and Restore presets popups, and why a change to situations.json was refused. The words of a condition and of the Applies line are in LIVERY_STRINGS_CONDITIONS.</sub>

### ページ見出し・ラベル

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSituationsLabel | Situations ページの衣装詳細の小見出し（SITUATIONS 欄） | SITUATIONS ({0}) | シチュエーション（{0}） | {0}=対象の名前。全部大文字のラベル。その下にその衣装が載るシチュエーション名の一覧 |
| kSituationalOutfits | Situations ページの見出し（対象ドロップダウン付き） | Situational Outfits for {0} | {0}のシチュエーションごとの衣装 | {0}=対象の名前（グループなら人型アイコン付き）。Dress ページの "Dress {0}" と対 |
| kNewSituation | Situations ページ下部のボタン（星アイコン付き） | New Situation... | 新しいシチュエーション... | カスタムシチュエーション有効時のみ。名前入力が続くので末尾 ... |

### シチュエーション一覧（左ペイン）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSituationList | 左ペインの見出し（(?) 付き） | Situation List | シチュエーション一覧 |  |
| kSituationListHelp | ↑のツールチップ | Each situation lists the outfits {0} can wear in it.⏎ The lowest applicable situation takes priority. Otherwise, the default outfit is worn. | 各シチュエーションには、そこで{0}が着られる衣装が並びます。⏎ 当てはまるシチュエーションのうち、一番下のものが優先されます。どれも当てはまらなければ、デフォルトの衣装を着ます。 | {0}=対象の名前。後ろに kSituationListHelpDrag が改行で続くことがある |
| kSituationListHelpDrag | ↑に続く行（カスタムシチュエーション有効時のみ） | Drag a situation by its grip to reorder it. | グリップをドラッグしてシチュエーションを並べ替えられます。 | 独立した一文。kSituationListHelp の直後に改行で連結 |
| kDefaultConditions | Default の見出しのツールチップ | Worn where no situation applies,⏎ and in combat. | どのシチュエーションにも当てはまらないときと、⏎ 戦闘中に着ます。 | Default の条件文。2行。kDefaultWornWhere+kDefaultWornInCombat と同じ内容を1テキストで |
| kItemsNotInWardrobe | Default の見出し下、衣装行の位置の灰色行 | Items not in the Wardrobe | ワードローブにないアイテム | Default が保存済み衣装を着ていないときの所持アイテム群。ドラッグ可 |

### 衣装行のドット・ツールチップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOutfitAllCarriedHint | Situations ページの衣装行、緑ドットのツールチップ | All items in this outfit are in your inventory. | この衣装のアイテムはすべて所持品にあります。 | プレイヤーが対象のときのみ。全部所持 |
| kOutfitNotCarriedHint | 同、黄ドットのツールチップ | Some items in this outfit aren't in your inventory.⏎ With \"Dress yourself from inventory only\" on, they won't be equipped. | この衣装には所持品にないアイテムがあります。⏎ 「自分は所持品だけで着替える」がオンのときは装備されません。 | "Dress yourself from inventory only" は設定ページの項目名と一致させる |
| kOutfitNoneCarriedHint | 同、薄くなった行全体のツールチップ | None of this outfit's items are in your inventory.⏎ With \"Dress yourself from inventory only\" on, nothing will be equipped. | この衣装のアイテムは所持品に一つもありません。⏎ 「自分は所持品だけで着替える」がオンのときは何も装備されません。 | 同上 |

### ランダム（サイコロ）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRandomLine | 見出しのサイコロのツールチップ 1行目 | One of these outfits is picked at random each time this situation begins. | このシチュエーションが始まるたびに、これらの衣装から1つがランダムに選ばれます。 | 後ろに kRandomNotWearing / kRandomAddAnother / kRandomClick のいずれかが改行で続く（グループ・遠方 NPC では単独） |
| kRandomNotWearing | ↑の2行目 | {0} is not wearing one of them now. | {0}は今、このどれも着ていません。 | {0}=対象の名前。独立した一文 |
| kRandomAddAnother | ↑の2行目 | Add another to pick from. | ランダムに選ぶには、もう1つ追加してください。 | 衣装が1つしかなく選び直せないとき |
| kRandomClick | ↑の2行目 | Click to pick again now. | クリックすると、今すぐ選び直します。 | サイコロがボタンとして効くとき |

### 衣装一覧（右ペイン）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOutfitList | 右ペインの見出し（(?) 付き） | Outfit List | 衣装一覧 |  |
| kOutfitListHelp | ↑のツールチップ | Drag an outfit onto a situation to add it, or between outfits to set its position.⏎ Drag it to another situation to move it, or back here to remove it.⏎ Click an outfit to preview it, or its arrow to see its items. | 衣装をシチュエーションにドラッグすると追加され、衣装の間にドラッグすると位置が決まります。⏎ 別のシチュエーションにドラッグすると移動し、ここに戻すと外れます。⏎ 衣装をクリックするとプレビューされ、矢印をクリックするとアイテムを確認できます。 | 3行 |

### Edit situation ポップアップ：Default の説明

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kDefaultOutfitOf | Default の Edit situation、名前欄の下の文 | This is {0}'s default outfit. | これは{0}のデフォルトの衣装です。 | {0}=対象の名前 |
| kDefaultWornWhere | Default の Applies 欄 1行目 | Worn where no {0}situation applies, | どの{0}シチュエーションにも当てはまらないときと、 | {0}=星アイコンのみ（名前なし）。末尾カンマで kDefaultWornInCombat に続く断片 |
| kDefaultWornInCombat | ↑の2行目 | and in combat. | 戦闘中に着ます。 | kDefaultWornWhere の続き（断片） |
| kAlwaysOverrides | 名前欄の下の赤文（1行/該当シチュエーション） | Always overrides {0}. | 常に{0}より優先されます。 | {0}=星付きのシチュエーション名 |

### 衣装詳細

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOpenInWardrobe | 衣装詳細のボタン（ワードローブアイコン付き） | Open in Wardrobe | ワードローブで開く | Back と並ぶ |

### Restore Presets

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRestorePresets | Situations ページ下部右端のリンク（(?) 付き） | Restore Presets | プリセット復元 | Groups ページでも同じリンク |
| kRestorePresetsHelp | ↑のツールチップ | Brings the preset situations back as installed: a removed one returns, empty, and a renamed or edited one gets its name and conditions back.⏎ Their order and nobody's outfits change. | プリセットのシチュエーションをインストール時の状態に戻します。削除したものは空の状態で戻り、名前や条件を変えたものは元の名前と条件に戻ります。⏎ 並び順と各キャラクターの衣装は変わりません。 | 2行 |
| kPresetsAsInstalled | ↑の灰色化の理由（ツールチップ） | Every preset situation is as installed. | プリセットのシチュエーションはすべてインストール時の状態です。 |  |
| kRestorePresetsQuestion | Restore Presets ポップアップのタイトル行 | Restore the preset situations? | プリセットのシチュエーションを元に戻しますか? | 下に変更内容の箇条書き、Restore / Cancel |

### Remove ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRemoveSituationQuestion | Remove ポップアップのタイトル行 | Remove {0}? | {0}を削除しますか? | {0}=星付きのシチュエーション名。下に Used by: と kHolderLine の箇条書き |
| kHolderLine | Remove ポップアップの箇条書き行 | {0}: {1} outfits | {0}: 衣装{1}件 | {0}=キャラクター名、{1}=そのシチュエーションに載る衣装数。Plugin.cpp で生成 |
| kRestoreBringsBack | Remove ポップアップの末尾文（プリセットで保持者なし） | Restore Presets can bring it back. | 「プリセット復元」で戻せます。 | Groups ページの Remove ポップアップでも共用。"Restore Presets" はリンク名と一致 |
| kRestoreBringsBackNoOutfits | 同（プリセットで保持者あり） | Restore Presets can bring it back, but not their outfits. | 「プリセット復元」で戻せますが、衣装は戻りません。 |  |

### New situation ポップアップ・名前欄

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kNameNewSituation | New situation ポップアップの先頭文 | Name the new situation. | 新しいシチュエーションの名前を入力してください。 |  |
| kSituationNameHint | 名前欄のツールチップ（未入力時にホバー） | Situation Name | シチュエーションの名前 | プレースホルダーは kNeedName |
| kUnnamedSituation | 名前欄の値（入力が空か使えないとき自動で入る名前） | Unnamed Situation | 名称未設定のシチュエーション | シチュエーション名として保存される |
| kNameLabel | Edit situation ポップアップの入力欄ラベル | Name | 名前 | Groups ページのエディタでも同じラベル |

### Edit situation ポップアップ：優先関係の警告

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kNeverWorn | 名前欄の下の赤文（見出しのツールチップにも） | Never worn: {0} takes priority whenever this situation applies. | 着用されません: {0}が常に優先されます。 | {0}=星付きのシチュエーション名。次行に kNeverWornFix |
| kNeverWornFix | ↑の次の行 | Add a condition, edit {0}, or change their order. | 着用するには、条件を追加するか、{0}を編集するか、優先順位を変更してください。 | {0}=星付きのシチュエーション名。独立した一文 |
| kMetButOverridden | 一覧の見出しのツールチップ 1行目 | Met now, but {0} takes priority. | 現在成立していますが、{0}が優先されます。 | {0}=星（Default なら人型）付きの名前。条件が成立中なのに別のが優先されているとき |

### Edit situation ポップアップ：Applies / Conditions

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kApplies | Applies 欄のラベル（(?) 付き、Default は (?) なし） | Applies | 適用条件 | 条件文の見出し |
| kConditions | Edit situation ポップアップ右列の見出し（(?) 付き） | Conditions | 条件 | Groups ページのエディタも同じラベル |
| kConditionsHelp | kApplies と kConditions の (?) のツールチップ | Applies when all conditions are met.⏎ If a condition has multiple values, meeting any one of them satisfies that condition. | すべての条件を満たすと適用されます。⏎ 1つの条件に複数の値がある場合は、いずれかを満たせばその条件が成立します。 |  |
| kMetNow | Applies 欄の条件リンクのツールチップ | Met now. | 現在成立 | カスタム無効時は空行を挟んで kTurnOnCustom が続く |
| kNotMetNow | 同上 | Not met now. | 現在不成立 | 同上 |
| kTurnOnCustom | ↑に続く行（または単独、カスタム無効時） | Turn on custom situations in the settings to edit. | 編集するには、設定でカスタムシチュエーションをオンにしてください。 |  |

### Edit situation ポップアップ：Random Outfit

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRandomOutfitFor | Edit situation のチェックボックスのラベル | Random Outfit (for {0}) | ランダムな衣装（{0}） | {0}=対象の名前 |
| kRandomOutfitHelp | ↑の (?) のツールチップ | On: Each time this situation begins, {0} wears a random outfit from the list until it ends. | オン: このシチュエーションが始まるたび、一覧からランダムに選んで着ます。 | {0}=対象の名前。"On:" で始まる |
| kSelectionChance | Random オン時の小見出し（(?) 付き） | Selection Chances | 選ばれる確率 | 下に衣装行と確率 |
| kSelectionChanceHelp | ↑のツールチップ | The chance each outfit is picked.⏎ Click an outfit to set its weight with the slider.⏎ An outfit with a weight of 0 is never picked. | 各衣装が選ばれる確率です。⏎ 衣装をクリックすると、スライダーで選ばれやすさを調整できます。⏎ 選ばれやすさが 0 の衣装は選ばれません。 | "weight" は kSelectionWeightValue の語と合わせる |
| kSelectionWeightValue | 衣装行の下に開くスライダー上の文字 | Selection Weight: {0} | 選ばれやすさ: {0} | {0}=0〜100 の整数。ImGui の書式に変換される |

### Edit situation ポップアップ：ボタン・リンク

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kDone | Edit situation ポップアップのボタン | Done | 完了 | 名前に問題があると灰色化 |
| kRemoveSituation | 同ポップアップ右端のリンク | Remove Situation | シチュエーションを削除 | Default では非表示。確認ポップアップが続く |
| kDuplicateSituation | 同ポップアップ左端のリンク | Duplicate Situation | シチュエーションを複製 | カスタム有効時のみ |

### 条件エディタ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kAddCondition | 条件エディタのドロップダウン（＋アイコン、プレースホルダー表示） | Add Condition... | 条件を追加... | Groups ページのエディタと共用 |
| kTargetHelp | 条件行の対象ドロップダウンのツールチップ | {0}: checks this character⏎ Player: checks you | {0}: このキャラクターを調べます⏎ プレイヤー: あなたを調べます | {0}=対象の名前。2行、"Player" は kPlayer と一致 |
| kTargetHelpPlayer | 同、プレイヤー自身のウィンドウで | {0}: checks each character wearing the outfit⏎ Player: always checks you | {0}: 衣装を着ているキャラクターを調べます⏎ プレイヤー: 常にあなたを調べます | {0}=プレイヤーの名前 |
| kAllowDuringCombat | 条件エディタのチェックボックス | Allow during combat | 戦闘中も適用 |  |
| kAllowDuringCombatTip | ↑のツールチップ | In combat, the default outfit is normally worn.⏎ On, this situation can apply in combat too. | 戦闘中は通常、デフォルトの衣装を着ます。⏎ オンにすると、このシチュエーションは戦闘中も適用されます。 | 2行。"On," で始まる |
| kAllowDuringCombatForced | ↑のツールチップ（In combat 条件で強制オン・灰色のとき） | On while the situation has an In combat condition. | シチュエーションに「戦闘中」の条件がある間はオンです。 | "In combat" は条件の値名と一致 |
| kAddLocation | Location 条件のリスト下のリンク | Add Location... | ロケーションを追加... | ポップアップが続くので末尾 ... |
| kAddSpell | Spell 条件のリスト下のリンク | Add Spell... | 呪文を追加... | 同上 |
| kRemoveThisLocation | Location 行の × のツールチップ | Remove this location. | このロケーションを外します。 |  |
| kRemoveThisSpell | Spell 行の × のツールチップ | Remove this spell. | この呪文を外します。 |  |
| kPluginNotLoaded | 灰色行（プラグイン未読込）のツールチップ | {0} is not loaded. | {0} は読み込まれていません。 | {0}=プラグインファイル名（例 Dawnguard.esm）。Groups ページのエディタと共用 |

### Add location ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kAddPlaceLead | Add location ポップアップの先頭文 | Add the place {0} is in. | {0}がいる場所を追加します。 | {0}=対象の名前 |
| kThisLocation | ラジオボタンの種別名 | This Location | このロケーション | kPlaceChoice の {0} になる |
| kThisLocationTip | ↑の (?) のツールチップ | The named place {0} is in.⏎ May include multiple rooms or outdoor areas. | {0}がいる、名前のついた場所です。⏎ 複数の部屋や屋外エリアを含むことがあります。 | {0}=対象の名前。2行 |
| kParentLocation | ラジオボタンの種別名（親ごとに1つ） | Parent Location | 親ロケーション | kPlaceChoice の {0} になる |
| kParentLocationTip | ↑の (?) のツールチップ | Includes {0} and every place in it. | {0}と、その中のすべての場所を含みます。 | {0}=This Location の場所名（対象の名前ではない） |
| kThisCell | ラジオボタンの種別名 | This Cell | このセル | kPlaceChoice の {0} になる |
| kThisCellTip | ↑の (?) のツールチップ | The individual area {0} is in.⏎ Typically an entire building interior or a section of the outdoors. | {0}がいる個別のエリアです。⏎ 通常は建物の内部全体か、屋外の一区画です。 | {0}=対象の名前。2行 |
| kPlaceChoice | ラジオボタンのラベル | {0} ({1}) | {0}（{1}） | {0}=種別名（This Location など）、{1}=場所の名前。断片 |
| kNothingToAdd | Add ボタン灰色化の理由（ツールチップ） | Nothing to add here. | ここには追加できる場所がありません。 | 候補が1つもないとき |
| kAlreadyListed | Add ボタン灰色化の理由／Add spell の灰色行のツールチップ末尾 | Already in the list. | すでに一覧にあります。 | FormPicker（空行を挟んで効果文の後）と Groups ページのエディタでも共用 |

### Add spell ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kAddSpellLead | Add spell ポップアップの先頭文 | Add a spell to look for on {0}. | {0}にかかっている呪文を条件に追加します。 | {0}=対象の名前 |
| kAddSpellLeadYou | 同、条件の対象がプレイヤーのとき | Add a spell to look for on you. | あなたにかかっている呪文を条件に追加します。 |  |
| kSearchByName | 検索欄のプレースホルダー | Search by name | 名前で検索 | FormPicker 共通（Groups の種族・派閥ピッカーも） |
| kShowAllSpells | Add spell のチェックボックス | Show all spells | すべての呪文 |  |
| kShowAllSpellsTip | ↑のツールチップ | All spells, powers, potions and scrolls, including those added by mods.⏎ ⏎ Off: Only spells known by {0} and those currently affecting them. | MOD で追加されたものを含む、すべての呪文、パワー、ポーション、巻物を表示します。⏎ ⏎ オフ: {0}が覚えている呪文と、今かかっている呪文のみ表示します。 | {0}=対象の名前。"Off:" 行あり |
| kShowPlayerSpells | Add spell のチェックボックス（NPC が対象のとき） | Show player spells | プレイヤーの呪文 | Show all spells オンで灰色化 |
| kShowPlayerSpellsTip | ↑のツールチップ | Also lists spells you know and those currently affecting you. | あなたが覚えている呪文と、今あなたにかかっている呪文も表示します。 |  |
| kOneSpellSelected | リスト下の件数行（1件） | 1 spell selected | 呪文を1個選択 |  |
| kSpellsSelected | リスト下の件数行 | {0} spells selected | 呪文を{0}個選択 | {0}=選択数（2以上） |
| kClearAll | 件数行右端のリンク | Clear All | すべて解除 | FormPicker 共通。0件で灰色化 |
| kTypeToSearch | リストが空のときの灰色行 | Type to search. | 入力して検索してください。 | FormPicker 共通。未入力時 |
| kNothingFound | リストが空のときの灰色行 | Nothing found. | 見つかりません。 | FormPicker 共通。検索結果なし |
| kMoreSpells | 件数行の下の行（100件超） | {0} more. Type more to narrow. | ほかに{0}件あります。さらに絞り込んでください。 | {0}=表示しきれない件数。Groups の種族・派閥ピッカーでも同じ文を使う |
| kSelectSpell | Add ボタン灰色化の理由（ツールチップ） | Select at least one spell. | 呪文を1つ以上選んでください。 | 0件選択時 |

### 書き込み拒否の理由（ページ下部の赤いエラー行）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kTooManySituations | New / Duplicate が拒否されたときのエラー行 | Livery cannot hold more situations. | Livery はこれ以上シチュエーションを持てません。 | 上限に達したとき |
| kTooManySituationsRestart | 同（削除済みが数に含まれるとき） | Livery cannot hold more situations; removed ones still count until the game is restarted. | Livery はこれ以上シチュエーションを持てません。削除したものも、ゲームを再起動するまで数に含まれます。 |  |
| kSituationRemoved | 保存・複製が拒否されたときのエラー行 | \"{0}\" has been removed. | 「{0}」は削除されています。 | {0}=シチュエーション名（引用符は文字列側） |
| kSituationRemovedAlready | Remove が拒否されたときのエラー行 | \"{0}\" has been removed already. | 「{0}」はすでに削除されています。 | {0}=シチュエーション名 |
| kDefaultNoConditions | 保存が拒否されたときのエラー行 | The default outfit has no conditions. | デフォルトの衣装に条件はありません。 | 通常は起きない |
| kSituationOrderMismatch | 保存が拒否されたときのエラー行 | The situations' order does not match the list. Open the window again. | シチュエーションの並び順が一覧と合いません。ウィンドウを開き直してください。 | 2文 |
| kDefaultNotDuplicated | Duplicate が拒否されたときのエラー行 | The default outfit cannot be duplicated. | デフォルトの衣装は複製できません。 | 通常は起きない |
| kDefaultNotRemoved | Remove が拒否されたときのエラー行（ログにも英語で） | The default outfit cannot be removed. | デフォルトの衣装は削除できません。 | 通常は起きない |

## 状況の条件

<sub>A situation's conditions (SituationRules.h): the preset situations' names, each kind's name, help and row words in the editor, its values, the operators, the Applies line, the times of day, and the lines about situations' names. An Applies clause is one condition's whole wording, {0} its values joined by ListSeparator and AppliesOr ("a town, a castle or a dungeon"); a line joins its clauses by ListSeparator and ends in AppliesEnd. A time's values: {0} the hour of 12, {1} the minutes in two digits, {2} the hour of 24, for a translation alone ("{2}:{1}").</sub>

### プリセット状況の名前

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kPresetDefault | プリセット状況の名前（Situation List、状況名欄、HUD） | Default | デフォルト | 英語は situations.json のキー（Situations::Name）と一致必須。翻訳は表示名で、他の状況に付けられない予約名（IsReservedName）。名前欄は63バイト上限 |
| kPresetTown | プリセット状況の名前（Situation List、状況名欄） | Town | 町 | 同上。英語＝ファイルのキー、翻訳は予約名 |
| kPresetCastle | プリセット状況の名前（Situation List、状況名欄） | Castle | 城 | 同上 |
| kPresetHome | プリセット状況の名前（Situation List、状況名欄） | Home | 自宅 | 同上 |
| kPresetSleep | プリセット状況の名前（Situation List、状況名欄） | Sleep | 睡眠 | 同上 |
| kPresetCold | プリセット状況の名前（Situation List、状況名欄） | Cold | 寒冷地 | 同上 |

### 条件の種類名

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kKindState | 条件の種類名（条件エディタの見出し、Add Condition... の行） | State | 状態 | kNothingSelected の {0} にも入る。Add Condition... ドロップダウンの幅は最長の種類名に合わせる |
| kKindLocationType | 条件の種類名（見出し、Add Condition...） | Location type | ロケーションの種類 | 同上 |
| kKindIndoors | 条件の種類名（見出し、Add Condition...） | Indoors / Outdoors | 屋内 / 屋外 | 同上 |
| kKindPlace | 条件の種類名（見出し、Add Condition...） | Specific Location | 特定のロケーション | 同上 |
| kKindWeather | 条件の種類名（見出し、Add Condition...） | Weather | 天候 | 同上 |
| kKindTimeOfDay | 条件の種類名（見出し、Add Condition...） | Time of day | 時刻 | 同上 |
| kKindSpell | 条件の種類名（見出し、Add Condition...） | Active Effects | 発動中の効果 | 同上 |
| kKindCrafting | 条件の種類名（見出し、Add Condition...） | Crafting | クラフト | 同上 |

### 条件の種類のヘルプ（見出しの (?)）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kTipState | 条件エディタ見出しの (?) ツールチップ | In combat: fighting.⏎ Weapon drawn: a weapon, spell or fists at the ready.⏎ Wading: wading in water, not swimming.⏎ Swimming: deep enough to swim.⏎ Sleeping: going to bed, in it or getting up. | 戦闘中: 戦闘している状態。⏎ 抜刀: 武器、呪文、素手を構えた状態。⏎ 浅瀬: 浅瀬にいるとき。泳いでいるときは該当しません。⏎ 水泳中: 泳いでいるときのみ。⏎ 睡眠中: ベッドに入るところ、寝ている間、起きるところ。 | 行の値名（In combat 等）と一致させる。⏎  で改行 |
| kTipLocationType | 条件エディタ見出しの (?) ツールチップ | Town: a city, town, settlement, inn or house.⏎ Castle: a jarl's palace or keep.⏎ Inn: an inn or tavern.⏎ Player home: a house you own.⏎ Dungeon: a cave, ruin, fort or other dungeon. | 町: 都市、町、集落、宿屋、民家。⏎ 城: 首長の宮殿や城館。⏎ 宿屋: 宿屋や酒場。⏎ プレイヤーホーム: あなたが所有する家。⏎ ダンジョン: 洞窟、遺跡、砦などのダンジョン。 | 値名と一致させる |
| kTipIndoors | 条件エディタ見出しの (?) ツールチップ | Indoors: inside a building, cave or other interior.⏎ Outdoors: anywhere else, ice caves included. | 屋内: 建物、洞窟などの屋内。⏎ 屋外: それ以外の場所と氷の洞窟。 | 値名と一致させる |
| kTipPlace | 条件エディタ見出しの (?) ツールチップ | In one of the locations listed.⏎ A location counts with every room and area in it. | 一覧のロケーションのいずれかにいるときです。⏎ ロケーションは、その中のすべての部屋やエリアを含みます。 |  |
| kTipWeather | 条件エディタ見出しの (?) ツールチップ | Rain and Snow: the weather outside, indoors too.⏎ Warm, Cool and Freezing region: the climate of the area, whatever the weather.⏎ Indoors is no region, except ice caves. | 雨と雪: 外の天候で、屋内でも該当します。⏎ 暖かい・涼しい・寒い地域: その土地の気候で、天候は問いません。⏎ 屋内はどの地域にも該当しません（氷の洞窟を除く）。 | 値名と一致させる |
| kTipTimeOfDay | 条件エディタ見出しの (?) ツールチップ | Game time.⏎ A range past midnight wraps, as 8 PM to 6 AM. | ゲーム内の時刻です。⏎ 20:00から6:00のように、日付をまたぐ範囲も指定できます。 | 例の時刻は固定文（kTime* の書式に合わせる） |
| kTipSpell | 条件エディタ見出しの (?) ツールチップ | A spell, power, shout, potion, food or other effect currently affecting {0}.⏎ Listed by spell name, not effect name.⏎ Any spell, scroll or potion with the same effects counts. | 呪文、パワー、シャウト、ポーション、食料など、今{0}にかかっている効果です。⏎ 効果名ではなく呪文名で表示されます。⏎ 同じ効果を持つ呪文、巻物、ポーションはどれも該当します。 | {0} = ウィンドウの対象名（NPC名、プレイヤー名、グループ名） |
| kTipCrafting | 条件エディタ見出しの (?) ツールチップ | Cooking: a cooking pot, spit or oven.⏎ Smithing: a forge, anvil, workbench or grindstone. | 料理: 鍋、焼き串、オーブン。⏎ 鍛冶: 炉、金床、作業台、砥石。 | 値名と一致させる |

### Add Condition... の行のツールチップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kAddTipState | Add Condition... ドロップダウンの行ツールチップ | In combat, weapon drawn, wading, swimming or sleeping. | 戦闘中、抜刀、浅瀬、水泳中、睡眠中。 | 一文。Indoors / Outdoors には無し |
| kAddTipLocationType | Add Condition... の行ツールチップ | A town, castle, inn, player home or dungeon. | 町、城、宿屋、プレイヤーホーム、ダンジョン。 |  |
| kAddTipPlace | Add Condition... の行ツールチップ | Locations you choose, such as Whiterun or Bleak Falls Barrow. | ホワイトランやブリーク・フォール墓地など、選んだロケーション。 |  |
| kAddTipWeather | Add Condition... の行ツールチップ | Rain, snow, or the climate of the region. | 雨、雪、またはその土地の気候。 |  |
| kAddTipTimeOfDay | Add Condition... の行ツールチップ | A range of game time, such as 8 PM to 6 AM. | 20:00から6:00のような、ゲーム内の時刻の範囲。 | 例の時刻は固定文 |
| kAddTipSpell | Add Condition... の行ツールチップ | A spell, power, shout, potion, food or other effect. | 呪文、パワー、シャウト、ポーション、食料などの効果。 |  |
| kAddTipCrafting | Add Condition... の行ツールチップ | Using a crafting station, mining or chopping wood. | クラフト台の使用、採掘、薪割り。 |  |

### 条件行の主語（エディタ）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSubjectLocationType | 条件エディタの行の先頭語 | The location type | ロケーションの種類 | 続けて演算子ドロップダウン（is / is any of…）と値。State・Crafting・Active Effects は代わりに「誰の」ドロップダウン（別セクション） |
| kSubjectIndoors | 条件エディタの行の先頭語 | The location is | ロケーションは | 続けて Indoors / Outdoors の1つのドロップダウンのみ（演算子なし） |
| kSubjectLocation | 条件エディタの行の先頭語 | The location | ロケーション | 続けて演算子（is / is not / is any of / is none of）と場所一覧 |
| kSubjectWeather | 条件エディタの行の先頭語 | The weather | 天候 | 続けて演算子と値 |
| kSubjectTime | 条件エディタの行の先頭語 | The time is | 時刻 | 続けて between / not between と [時刻] and [時刻] |

### 演算子（条件行のドロップダウン）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOperatorIs | 演算子ドロップダウン（State、Location type、Specific Location、Weather） | is | は | 選択が1つ以下のとき。主語または「誰の」の後に続く |
| kOperatorIsNot | 演算子ドロップダウン（同上） | is not | は次でない | 同上の否定 |
| kOperatorIsAnyOf | 演算子ドロップダウン（同上） | is any of | は次のいずれか | 2つ以上選択のとき |
| kOperatorIsNoneOf | 演算子ドロップダウン（同上） | is none of | は次のいずれでもない | 2つ以上選択の否定 |
| kOperatorHas | 演算子ドロップダウン（Active Effects） | is affected by | に次の効果がある | 「誰の」の後に続く。呪文が1つ以下のとき |
| kOperatorHasNot | 演算子ドロップダウン（Active Effects） | is not affected by | に次の効果がない | 否定 |
| kOperatorHasAnyOf | 演算子ドロップダウン（Active Effects） | is affected by any of | に次のいずれかがある | 2つ以上のとき |
| kOperatorHasNoneOf | 演算子ドロップダウン（Active Effects） | is not affected by any of | に次のいずれもない | 2つ以上の否定 |
| kOperatorDoing | 演算子ドロップダウン（Crafting） | is doing | は次を作業中 | 「誰の」の後に続く。1つ以下のとき |
| kOperatorNotDoing | 演算子ドロップダウン（Crafting） | is not doing | は次を作業中でない | 否定 |
| kOperatorDoingAnyOf | 演算子ドロップダウン（Crafting） | is doing any of | は次のいずれかを作業中 | 2つ以上のとき |
| kOperatorDoingNoneOf | 演算子ドロップダウン（Crafting） | is doing none of | は次のいずれも作業中でない | 2つ以上の否定 |
| kOperatorBetween | 演算子ドロップダウン（Time of day） | between | は次の範囲内 | kSubjectTime の後、[時刻] and [時刻] の前 |
| kOperatorNotBetween | 演算子ドロップダウン（Time of day） | not between | は次の範囲外 | 否定 |
| kTimeRangeAnd | Time of day 行の2つの時刻ドロップダウンの間の語 | and | 〜 | 「[8 PM] and [6 AM]」。幅計算に使われる |
| kSelectValues | 値ドロップダウンの未選択時プレビュー（灰色） | Select... | 選択... |  |

### 条件の値（値ドロップダウンの行）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kValueTown | 値ドロップダウンの行（Location type） | Town | 町 | 選択したものがドロップダウンのプレビューに ListSeparator で連結される |
| kValueCastle | 値ドロップダウンの行（Location type） | Castle | 城 |  |
| kValueInn | 値ドロップダウンの行（Location type） | Inn | 宿屋 |  |
| kValuePlayerHome | 値ドロップダウンの行（Location type） | Player home | プレイヤーホーム |  |
| kValueDungeon | 値ドロップダウンの行（Location type） | Dungeon | ダンジョン |  |
| kValueIndoors | Indoors 行のドロップダウンの選択肢 | Indoors | 屋内 | 演算子の位置に出る（kSubjectIndoors の直後） |
| kValueOutdoors | Indoors 行のドロップダウンの選択肢 | Outdoors | 屋外 | 同上（否定側） |
| kValueRain | 値ドロップダウンの行（Weather） | Rain | 雨 |  |
| kValueSnow | 値ドロップダウンの行（Weather） | Snow | 雪 |  |
| kValueWarmRegion | 値ドロップダウンの行（Weather） | Warm region | 暖かい地域 | 区切り線の下（気候グループ）。行にツールチップ kTipWarmRegion |
| kValueCoolRegion | 値ドロップダウンの行（Weather） | Cool region | 涼しい地域 | ツールチップ kTipCoolRegion |
| kValueFreezingRegion | 値ドロップダウンの行（Weather） | Freezing region | 寒い地域 | ツールチップ kTipFreezingRegion |
| kValueInCombat | 値ドロップダウンの行（State） | In combat | 戦闘中 | ツールチップ kTipInCombat / kTipInCombatNotAllowed |
| kValueWeaponDrawn | 値ドロップダウンの行（State） | Weapon drawn | 抜刀 | ツールチップ kTipWeaponDrawn |
| kValueWading | 値ドロップダウンの行（State） | Wading | 浅瀬 | 区切り線の下（水グループ）。ツールチップ kTipWading |
| kValueSwimming | 値ドロップダウンの行（State） | Swimming | 水泳中 | ツールチップ kTipSwimming |
| kValueSleeping | 値ドロップダウンの行（State） | Sleeping | 睡眠中 | 区切り線の下。ツールチップ kTipSleeping |
| kValueAlchemy | 値ドロップダウンの行（Crafting） | Alchemy | 錬金術 |  |
| kValueCooking | 値ドロップダウンの行（Crafting） | Cooking | 料理 | ツールチップ kTipCooking |
| kValueEnchanting | 値ドロップダウンの行（Crafting） | Enchanting | 付呪 |  |
| kValueSmithing | 値ドロップダウンの行（Crafting） | Smithing | 鍛冶 | 区切り線の下（鍛冶グループ）。ツールチップ kTipSmithing |
| kValueSmelting | 値ドロップダウンの行（Crafting） | Smelting | 製錬 |  |
| kValueTanning | 値ドロップダウンの行（Crafting） | Tanning | 皮なめし |  |
| kValueMining | 値ドロップダウンの行（Crafting） | Mining | 採掘 | 区切り線の下（採集グループ） |
| kValueWoodcutting | 値ドロップダウンの行（Crafting） | Woodcutting | 薪割り |  |

### 値のツールチップ（値ドロップダウンの行にホバー）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kTipWarmRegion | 値ドロップダウンの行ツールチップ（Weather） | Southern forests such as the Rift and Falkreath. | リフトやファルクリースなど、南部の森林地帯。 |  |
| kTipCoolRegion | 値ドロップダウンの行ツールチップ（Weather） | Plains and hills such as Whiterun and the Reach.⏎ A mod's land too, unless it often snows there. | ホワイトランやリーチなどの平原や丘陵。⏎ MOD の土地も、雪が多くなければここに含まれます。 | ⏎  で2行 |
| kTipFreezingRegion | 値ドロップダウンの行ツールチップ（Weather） | Snowy lands, high mountains, the northern coast and ice caves. | 雪原、高山、北の海岸、氷の洞窟。 |  |
| kTipInCombat | 値ドロップダウンの行ツールチップ（State） | Fighting. | 戦闘している状態です。 | Allow during combat がオン、または行が否定のとき |
| kTipInCombatNotAllowed | 値ドロップダウンの行ツールチップ（State） | Fighting.⏎ ⏎ Never holds while Allow during combat is off. | 戦闘している状態です。⏎ ⏎ 「戦闘中も適用」がオフの間は該当しません。 | Allow during combat がオフで行が否定でないとき kTipInCombat の代わり。「Allow during combat」は設定ラベルと一致必須 |
| kTipWeaponDrawn | 値ドロップダウンの行ツールチップ（State） | A weapon, spell or fists at the ready. | 武器、呪文、素手を構えた状態です。 |  |
| kTipWading | 値ドロップダウンの行ツールチップ（State） | Wading in water, not swimming. | 浅瀬にいるとき。⏎ 泳いでいるときは該当しません。 |  |
| kTipSwimming | 値ドロップダウンの行ツールチップ（State） | Deep enough to swim. | 泳いでいるときのみ。 |  |
| kTipSleeping | 値ドロップダウンの行ツールチップ（State） | Going to bed, in it or getting up. | ベッドに入るところ、寝ている間、起きるところです。 |  |
| kTipCooking | 値ドロップダウンの行ツールチップ（Crafting） | A cooking pot, spit or oven. | 鍋、焼き串、オーブン。 |  |
| kTipSmithing | 値ドロップダウンの行ツールチップ（Crafting） | A forge, anvil, workbench or grindstone. | 炉、金床、作業台、砥石。 |  |

### Applies 行の値の語（節の {0} に入る断片）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kPhraseTown | Applies 行の値の語（Location type） | a town | 町 | 断片。kClauseLocationType / kClauseNotLocationType の {0} に、複数は ListSeparator と AppliesOr で連結（「in a town, a castle or a dungeon」） |
| kPhraseCastle | Applies 行の値の語（Location type） | a castle | 城 | 同上 |
| kPhraseInn | Applies 行の値の語（Location type） | an inn | 宿屋 | 同上 |
| kPhrasePlayerHome | Applies 行の値の語（Location type） | a player home | プレイヤーホーム | 同上 |
| kPhraseDungeon | Applies 行の値の語（Location type） | a dungeon | ダンジョン | 同上 |
| kPhraseRain | Applies 行の値の語（Weather） | rain | 雨 | 断片。kClauseWeather / kClauseNotWeather の {0} に連結 |
| kPhraseSnow | Applies 行の値の語（Weather） | snow | 雪 | 同上 |
| kPhraseWarmRegion | Applies 行の値の語（Weather） | a warm region | 暖かい地域 | 同上 |
| kPhraseCoolRegion | Applies 行の値の語（Weather） | a cool region | 涼しい地域 | 同上 |
| kPhraseFreezingRegion | Applies 行の値の語（Weather） | a freezing region | 寒い地域 | 同上 |
| kPhraseInCombat | Applies 行の値の語（State） | in combat | 戦闘中 | 断片。kClauseState 系の {0} に連結（「in combat or at the ready」「while you are swimming」）。先頭に来ると ASCII 頭文字が大文字化される |
| kPhraseWeaponDrawn | Applies 行の値の語（State） | at the ready | 抜刀中 | 同上 |
| kPhraseWading | Applies 行の値の語（State） | wading | 浅瀬 | 同上 |
| kPhraseSwimming | Applies 行の値の語（State） | swimming | 水泳中 | 同上 |
| kPhraseSleeping | Applies 行の値の語（State） | sleeping | 睡眠中 | 同上 |
| kPhraseAlchemy | Applies 行の値の語（Crafting） | at an alchemy lab | 錬金術中 | 断片。Crafting は State と同じ節（kClauseState 系）の {0} に連結（「smithing or tanning」「while you are cooking」） |
| kPhraseCooking | Applies 行の値の語（Crafting） | cooking | 料理中 | 同上 |
| kPhraseEnchanting | Applies 行の値の語（Crafting） | enchanting | 付呪中 | 同上 |
| kPhraseSmithing | Applies 行の値の語（Crafting） | smithing | 鍛冶中 | 同上 |
| kPhraseSmelting | Applies 行の値の語（Crafting） | smelting | 製錬中 | 同上 |
| kPhraseTanning | Applies 行の値の語（Crafting） | tanning | 皮なめし中 | 同上 |
| kPhraseMining | Applies 行の値の語（Crafting） | mining | 採掘中 | 同上 |
| kPhraseWoodcutting | Applies 行の値の語（Crafting） | chopping wood | 薪割り中 | 同上 |

### Applies 行の節（状況の Applies 欄と Situation List のツールチップ）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kClauseState | Applies 行の節（State、Crafting） | {0} | {0} | {0} = kPhrase* を ListSeparator / AppliesOr で連結したもの。節同士は ListSeparator で連結し AppliesEnd で終わる。先頭の ASCII 小文字は大文字化。着用者を読む行 |
| kClauseNotState | Applies 行の節（State、Crafting） | not {0} | {0}でない | 同上の否定 |
| kClauseYouState | Applies 行の節（State、Crafting） | while you are {0} | あなたが{0} | 行がプレイヤーを読むとき（対象が NPC / グループで「誰の」がプレイヤー） |
| kClauseYouNotState | Applies 行の節（State、Crafting） | while you are not {0} | あなたが{0}でない | 同上の否定 |
| kClauseLocationType | Applies 行の節（Location type） | in {0} | {0}にいる | {0} = kPhraseTown 等の連結 |
| kClauseNotLocationType | Applies 行の節（Location type） | not in {0} | {0}にいない | 否定 |
| kClauseIndoors | Applies 行の節（Indoors / Outdoors） | indoors | 屋内にいる | 値なしの丸ごとの節 |
| kClauseOutdoors | Applies 行の節（Indoors / Outdoors） | outdoors | 屋外にいる | 否定側の節 |
| kClausePlace | Applies 行の節（Specific Location） | at {0} | {0}にいる | {0} = ゲーム内のロケーション名の連結（翻訳不可の固有名） |
| kClauseNotPlace | Applies 行の節（Specific Location） | not at {0} | {0}にいない | 否定 |
| kClauseWeather | Applies 行の節（Weather） | in {0} | {0}のとき | {0} = kPhraseRain 等の連結 |
| kClauseNotWeather | Applies 行の節（Weather） | not in {0} | {0}でないとき | 否定 |
| kClauseTime | Applies 行の節（Time of day） | from {0} to {1} | {0}から{1}まで | {0} = 開始時刻、{1} = 終了時刻（kTime* の書式） |
| kClauseNotTime | Applies 行の節（Time of day） | not from {0} to {1} | {0}から{1}まで以外 | 否定 |
| kClauseAnyHour | Applies 行の節（Time of day） | at any hour | 終日 | 開始と終了が同じ時刻のとき kClauseTime の代わり |
| kClauseNotAnyHour | Applies 行の節（Time of day） | not at any hour | 終日以外 | 同上の否定 |
| kClauseSpell | Applies 行の節（Active Effects） | while {0} is on | {0}がかかっている | {0} = 呪文名の連結（ゲーム内名） |
| kClauseNotSpell | Applies 行の節（Active Effects） | not while {0} is on | {0}がかかっていない | 否定 |
| kClauseYouSpell | Applies 行の節（Active Effects） | while {0} is on you | あなたに{0}がかかっている | 行がプレイヤーを読むとき |
| kClauseYouNotSpell | Applies 行の節（Active Effects） | not while {0} is on you | あなたに{0}がかかっていない | 同上の否定 |
| kAppliesOr | Applies 行の最後の値の前の連結語 |  or  | または | 断片。英語は前後に空白を含む。「a, b or c」の or。前の区切りは ListSeparator |
| kAppliesEnd | Applies 行の末尾 | . | 。 | 節の連結の最後に付く句点 |
| kNeverApplies | Applies 欄（条件が1つもない状況） | - | - | Situations ページの Applies 欄と Situation List のツールチップ |
| kNothingSelected | Applies 行の節（値・場所・呪文が未選択の行） | {0} (nothing selected) | {0}（未選択） | {0} = 条件の種類名（kKind*）。灰色で表示 |

### 時刻の書式（時刻ドロップダウンと Applies 行）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kTimeAm | 時刻の書式（Time of day の時刻ドロップダウン、Applies 行） | {0} AM | {2}:{1} | {0} = 12時間制の時、{1} = 分2桁、{2} = 24時間制の時。分が0の午前。翻訳は {2}:{1} のみでも可。30分刻み。ドロップダウン幅は最長の時刻に合わせる |
| kTimeAmMinutes | 時刻の書式（同上） | {0}:{1} AM | {2}:{1} | 分が0でない午前 |
| kTimePm | 時刻の書式（同上） | {0} PM | {2}:{1} | 分が0の午後。12 PM = 正午 |
| kTimePmMinutes | 時刻の書式（同上） | {0}:{1} PM | {2}:{1} | 分が0でない午後 |

### 状況名についての文

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kForSituations | Wardrobe と Situations ページの衣装リスト行の小文字（着用先の状況） | For {0} | {0}用 | {0} = 状況名を ListSeparator で連結したもの（Default を除く） |
| kCopyName | Duplicate Situation の新しい名前 | {0} - Copy | {0} - コピー | {0} = 元の状況名。63バイト（UTF-8）に収まるよう元の名前が切り詰められる |
| kCopyNameNumbered | Duplicate Situation の新しい名前（同名があるとき） | {0} - Copy {1} | {0} - コピー {1} | {0} = 元の名前、{1} = 連番。同じ上限 |
| kNameEverySituation | Situations ページの保存エラー（状況名の検査） | Enter a name for every situation. | すべてのシチュエーションに名前を入力してください。 | ウィンドウのエラー表示とログ（ログは英語） |
| kTwoSituationsNamed | Situations ページの保存エラー（状況名の検査） | Two situations are named \"{0}\". | 「{0}」という名前のシチュエーションが2つあります。 | {0} = 重複した名前（表示名） |
| kSituationNameTaken | Situations ページ名前欄の注意（入力中） | A situation named \"{0}\" already exists. | 「{0}」という名前のシチュエーションはすでにあります。 | {0} = 入力した名前 |
| kPresetNameReserved | Situations ページ名前欄の注意（入力中）、保存の拒否 | The name \"{0}\" is reserved for a preset situation. | 「{0}」はプリセットのシチュエーションの名前なので使えません。 | {0} = 入力した名前。プリセットの英語キーと翻訳名の両方が予約 |
| kRestoreLineRestored | Restore Presets ポップアップの変更一覧の行 | {0}: restored | {0}: 復元 | {0} = 現在の状況名（表示名）。削除済みのプリセット |
| kRestoreLineName | Restore Presets ポップアップの行 | {0}: name reset | {0}: 名前をリセット | {0} = 現在の名前。名前だけ変えたプリセット |
| kRestoreLineConditions | Restore Presets ポップアップの行 | {0}: conditions reset | {0}: 条件をリセット | {0} = 名前。条件だけ変えたプリセット |
| kRestoreLineBoth | Restore Presets ポップアップの行 | {0}: name and conditions reset | {0}: 名前と条件をリセット | {0} = 名前。名前と条件を変えたプリセット |

## Groups ページ

<sub>The Groups page (docs/npc-groups.md §9): its list, why a group cannot dress, the New group, Remove and Restore presets popups, the preset groups' names, in GroupFactions::kPresets' order (GroupTable::kPresetNames), each in English its key; the group editor's buttons, conditions and its pickers; the shipped factions' labels (GroupFactions::kShipped).</sub>

### グループページ（見出し・一覧）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kGroupsSubtitle | グループページの見出し下の小見出し | NPCs that match a group wear its outfits. | グループの条件に合う NPC は、そのグループの衣装を着ます。 |  |
| kGroupList | グループページの一覧のラベル | Group List | グループ一覧 |  |
| kGroupListHelp | グループ一覧ラベルの (?) のツールチップ | If an NPC matches several groups, the lowest group with an outfit for the current situation takes priority.⏎ Drag a group by its grip to reorder it. | NPC が複数のグループの条件に合う場合、現在のシチュエーションに衣装が割り当てられているグループのうち、一番下のものが優先されます。⏎ グリップをドラッグしてグループを並べ替えられます。 | 2文、⏎  区切り |
| kNewGroup | グループページのボタン | New Group... | 新規グループ... | 人型アイコン付き、「...」で新規グループポップアップを開く |
| kNameNewGroup | 新規グループポップアップの本文 | Name the new group. | 新しいグループの名前を入力してください。 | 名前入力欄の上の1行 |
| kGroupNameHint | 新規グループポップアップの入力欄のプレースホルダー | Group Name | グループ名 |  |
| kGroupsCount | グループ一覧の件数行 | {0} groups | グループ {0}件 | {0}＝一覧の件数（0 でも表示） |
| kNoGroups | グループ一覧の行（空のとき） | No groups yet. | グループはまだありません。 |  |

### グループが着せられない理由（一覧の行の右端）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kGroupNoOutfit | グループ一覧の行の右端の薄字 | No outfit | 衣装なし | どのシチュエーションにも衣装がない。短く、1行の行末に収める |
| kGroupNoConditions | グループ一覧の行の右端の薄字 | No conditions | 条件なし | 条件がひとつもない。短く |
| kGroupHostileOff | グループ一覧の行の右端の薄字 | Hostile NPCs excluded | 敵対勢力の NPC は対象外 | 設定「Include hostile NPCs」がオフで敵対派閥を含むとき。短く |

### 削除ポップアップ

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRemoveGroupQuestion | 削除ポップアップのタイトル行 | Remove {0}? | {0}を削除しますか? | {0}＝グループ名（人型アイコン付きで描画） |
| kGroupWornBy | 削除ポップアップの本文 | Worn by {0} NPCs | {0}人の NPC が着用中 | {0}＝いま着せている NPC の人数（1 以上のときだけ表示） |
| kRestoreGroupBringsBack | 削除ポップアップの本文 | Restore Presets can bring this group back, but not its outfits. | 「プリセット復元」でグループを戻せますが、衣装の割り当ては戻りません。 | プリセットかつ衣装ありのときだけ。衣装なしなら共通の kRestoreBringsBack |

### プリセット復元

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kRestoreGroupsHelp | 「プリセット復元」リンクの (?) のツールチップ | Restores the original names and conditions of preset groups.⏎ Removed presets come back with no outfits.⏎ The groups' outfits and order are kept. | プリセットグループの名前と条件を初期状態に戻します。⏎ 削除されたグループは衣装の割り当てがない状態で復元されます。⏎ 既存の衣装の割り当てと並び順は維持されます。 | 3文、⏎  区切り |
| kGroupPresetsAsInstalled | 灰色化の理由（プリセット復元リンク） | No preset groups need restoring. | 復元が必要なプリセットグループはありません。 | 復元の必要がないときのホバー |
| kRestoreGroupsQuestion | プリセット復元ポップアップの本文 | Restore the preset groups? | プリセットグループを元に戻しますか? | 下に変更内容の箇条書きが続く |
| kGroupPresetNameReserved | 名前入力欄の下の赤字・作成ボタンの灰色化の理由 | The name \"{0}\" is reserved for a preset group. | 「{0}」はプリセットグループ用の名前です。 | {0}＝入力した名前。新規・編集の両方、保存時の拒否理由にも使う |

### プリセットグループの名前

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kGroupPresetEveryone | プリセットグループの名前 | Everyone | 全員 | GroupTable::kPresetNames のキー。英語は groups.json に保存される名前と一致必須 |
| kGroupPresetCommoners | プリセットグループの名前 | Commoners | 庶民 | 同上。兵士・宮廷・敵対派閥を除く全員 |
| kGroupPresetGuards | プリセットグループの名前 | Guards | 衛兵 | 同上。kFactionGuards と同じ語 |
| kGroupPresetBandits | プリセットグループの名前 | Bandits | 山賊 | 同上。kFactionBandits と同じ語 |

### エディタ（右列）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSelectGroupToEdit | エディタ右列の灰色の文（未選択時） | Select a group to edit | 編集するグループを選んでください |  |
| kSetSituations | エディタ下部のボタン | Set Situations | シチュエーションを設定 | 星アイコン付き、隣は「Dress」(kPageDress) |
| kGroupDressTip | エディタの Dress ボタンのツールチップ | Dress this group from the current target's inventory.⏎ You can also pick a group from the title of the Dress page. | このグループを着せ替えます。⏎ 着替えページのタイトルからもグループを選べます。 | 2文、⏎  区切り |
| kGroupSituationsTip | エディタの Set Situations ボタンのツールチップ | Set this group's situational outfits.⏎ You can also pick a group from the title of the Situations page. | このグループのシチュエーション別の衣装を設定します。⏎ シチュエーションページのタイトルからもグループを選べます。 | 2文、⏎  区切り |
| kGroupConditionsHelp | 「Conditions」ラベルの (?) のツールチップ | An NPC matches when all conditions are met.⏎ If a condition has multiple values, meeting any one of them satisfies that condition. | すべての条件を満たす NPC が対象になります。⏎ 1つの条件に複数の値がある場合は、いずれかを満たせばその条件が成立します。 | 2文、⏎  区切り |

### 条件の種類・文の部品

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kKindFaction | 条件の種類名（条件枠の見出し・Add Condition の選択肢） | Faction | 派閥 |  |
| kKindSex | 条件の種類名（条件枠の見出し・Add Condition の選択肢） | Sex | 性別 |  |
| kKindRace | 条件の種類名（条件枠の見出し・Add Condition の選択肢） | Race | 種族 |  |
| kTipFaction | 条件枠「Faction」の (?) のツールチップ | Who the NPC works for or belongs to, such as the guards, a hold or a trade. | 衛兵、領地、職業など、NPC の所属先です。 |  |
| kSubjectNpc | 条件の行の主語 | The NPC | NPC | 断片：「The NPC」+ 演算子ドロップダウン（+ 値）で1文になる |
| kSubjectRace | 条件の行の主語 | The race | 種族 | 断片：「The race」+ 演算子（is / is any of 等）+ 種族一覧 |
| kOperatorIn | 条件の行の演算子（ドロップダウン） | is in | は次に所属 | 断片：主語の後、派閥1件のとき |
| kOperatorNotIn | 条件の行の演算子（ドロップダウン） | is not in | は次に所属しない | 断片：否定側、派閥1件のとき |
| kOperatorInAnyOf | 条件の行の演算子（ドロップダウン） | is in any of | は次のいずれかに所属 | 断片：派閥が複数のとき |
| kOperatorInNoneOf | 条件の行の演算子（ドロップダウン） | is in none of | は次のいずれにも所属しない | 断片：否定側、派閥が複数のとき |
| kValueMale | 条件の値（Sex のドロップダウン） | Male | 男性 |  |
| kValueFemale | 条件の値（Sex のドロップダウン） | Female | 女性 |  |

### 派閥・種族の追加と削除

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kAddFaction | 条件枠内のリンク | Add Faction... | 派閥を追加... | 「...」でピッカーを開く |
| kAddRace | 条件枠内のリンク | Add Race... | 種族を追加... | 「...」でピッカーを開く |
| kRemoveThisFaction | 条件枠内の派閥行の × のツールチップ | Remove this faction. | この派閥を外します。 |  |
| kRemoveThisRace | 条件枠内の種族行の × のツールチップ | Remove this race. | この種族を外します。 |  |

### 派閥・種族ピッカー

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kAddFactionLead | 派閥ピッカーの先頭の説明文 | Add a faction to this condition. | 派閥を条件に追加します。 | 幅がポップアップ幅の下限になる |
| kAddRaceLead | 種族ピッカーの先頭の説明文 | Add a race to this condition. | 種族を条件に追加します。 | 同上 |
| kOneFactionSelected | 派閥ピッカーの件数行 | 1 faction selected | 派閥を1個選択 | 選択1件のとき |
| kFactionsSelected | 派閥ピッカーの件数行 | {0} factions selected | 派閥を{0}個選択 | {0}＝選択数（2 以上） |
| kOneRaceSelected | 種族ピッカーの件数行 | 1 race selected | 種族を1個選択 | 選択1件のとき |
| kRacesSelected | 種族ピッカーの件数行 | {0} races selected | 種族を{0}個選択 | {0}＝選択数（2 以上） |
| kSelectFaction | 灰色化の理由（派閥ピッカーの Add） | Select at least one faction. | 派閥を1つ以上選んでください。 |  |
| kSelectRace | 灰色化の理由（種族ピッカーの Add） | Select at least one race. | 種族を1つ以上選んでください。 |  |

### 派閥ピッカーのラベル：フォロワー・兵士

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kFactionCurrentFollower | 派閥ピッカーのラベル（Followers 節） | Current Follower | 現在のフォロワー | 派閥ではなく「現在のフォロワー」という Livery 独自の条件。条件行・ツールチップにも同じ語 |
| kFactionGuards | 派閥ピッカーのラベル（Soldiers 節） | Guards | 衛兵 | IsGuardFaction。プリセット Guards と同じ語 |
| kFactionImperialLegion | 派閥ピッカーのラベル（Soldiers 節） | Imperial Legion | 帝国軍 | CWImperialFaction |
| kFactionStormcloaks | 派閥ピッカーのラベル（Soldiers 節） | Stormcloaks | ストームクローク | CWSonsFaction |
| kFactionThalmor | 派閥ピッカーのラベル（Soldiers 節） | Thalmor | サルモール | ThalmorFaction |
| kFactionPenitusOculatus | 派閥ピッカーのラベル（Soldiers 節） | Penitus Oculatus | ペニトゥス・オクラトゥス | PenitusOculatusFaction |
| kFactionDawnguard | 派閥ピッカーのラベル（Guilds 節） | Dawnguard | ドーンガード | DLC1HunterFaction（Dawnguard.esm） |
| kFactionRavenRockGuards | 派閥ピッカーのラベル（Soldiers 節） | Raven Rock guards | レイヴン・ロックの衛兵 | DLC2RavenRockGuardFaction（Dragonborn.esm） |

### 派閥ピッカーのラベル：ギルド

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kFactionCompanions | 派閥ピッカーのラベル（Guilds 節） | Companions | 同胞団 | CompanionsFaction |
| kFactionCollege | 派閥ピッカーのラベル（Guilds 節） | College of Winterhold | ウィンターホールド大学 | CollegeofWinterholdFaction |
| kFactionThievesGuild | 派閥ピッカーのラベル（Guilds 節） | Thieves Guild | 盗賊ギルド | ThievesGuildFaction |
| kFactionDarkBrotherhood | 派閥ピッカーのラベル（Guilds 節） | Dark Brotherhood | 闇の一党 | DarkBrotherhoodFaction |
| kFactionKhajiitCaravans | 派閥ピッカーのラベル（Guilds 節） | Khajiit caravans | カジートのキャラバン | KhajiitCaravanFaction |

### 派閥ピッカーのラベル：職業（ラベル順に並ぶ）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kFactionJarls | 派閥ピッカーのラベル（Jobs 節） | Jarls | 首長 | JobJarlFaction。この節はラベルの文字順に並ぶ |
| kFactionStewards | 派閥ピッカーのラベル（Jobs 節） | Stewards | 執政 | JobStewardFaction |
| kFactionCourtWizards | 派閥ピッカーのラベル（Jobs 節） | Court wizards | 王宮魔術師 | JobCourtWizardFaction |
| kFactionHousecarls | 派閥ピッカーのラベル（Jobs 節） | Housecarls | 私兵 | JobHousecarlFaction |
| kFactionBlacksmiths | 派閥ピッカーのラベル（Jobs 節） | Blacksmiths | 鍛冶屋 | JobBlacksmithFaction |
| kFactionInnkeepers | 派閥ピッカーのラベル（Jobs 節） | Innkeepers | 宿屋の主人 | JobInnkeeperFaction |
| kFactionMerchants | 派閥ピッカーのラベル（Jobs 節） | Merchants | 商人 | JobMerchantFaction |
| kFactionApothecaries | 派閥ピッカーのラベル（Jobs 節） | Apothecaries | 薬屋 | JobApothecaryFaction |
| kFactionFarmers | 派閥ピッカーのラベル（Jobs 節） | Farmers | 農民 | JobFarmerFaction |
| kFactionLumberjacks | 派閥ピッカーのラベル（Jobs 節） | Lumberjacks | 木こり | JobLumberjackFaction |
| kFactionMiners | 派閥ピッカーのラベル（Jobs 節） | Miners | 鉱山労働者 | JobMinerFaction |
| kFactionPriests | 派閥ピッカーのラベル（Jobs 節） | Priests | 司祭 | JobPriestFaction |
| kFactionBards | 派閥ピッカーのラベル（Jobs 節） | Bards | 吟遊詩人 | JobBardFaction |

### 派閥ピッカーのラベル：領（ラベル順に並ぶ）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kFactionWhiterun | 派閥ピッカーのラベル（Holds 節） | Whiterun Hold | ホワイトラン領 | CrimeFactionWhiterun（犯罪派閥＝領の住民）。この節はラベルの文字順 |
| kFactionEastmarch | 派閥ピッカーのラベル（Holds 節） | Eastmarch Hold | イーストマーチ領 | CrimeFactionEastmarch |
| kFactionFalkreath | 派閥ピッカーのラベル（Holds 節） | Falkreath Hold | ファルクリース領 | CrimeFactionFalkreath |
| kFactionHaafingar | 派閥ピッカーのラベル（Holds 節） | Haafingar Hold | ハーフィンガル領 | CrimeFactionHaafingar |
| kFactionHjaalmarch | 派閥ピッカーのラベル（Holds 節） | Hjaalmarch Hold | ハイヤルマーチ領 | CrimeFactionHjaalmarch |
| kFactionPale | 派閥ピッカーのラベル（Holds 節） | Pale Hold | ペイル領 | CrimeFactionPale |
| kFactionReach | 派閥ピッカーのラベル（Holds 節） | Reach Hold | リーチ領 | CrimeFactionReach |
| kFactionRift | 派閥ピッカーのラベル（Holds 節） | Rift Hold | リフト領 | CrimeFactionRift |
| kFactionWinterhold | 派閥ピッカーのラベル（Holds 節） | Winterhold Hold | ウィンターホールド領 | CrimeFactionWinterhold |

### 派閥ピッカーのラベル：敵対（ラベル順に並ぶ）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kFactionBandits | 派閥ピッカーのラベル（Hostile 節） | Bandits | 山賊 | BanditFaction。プリセット Bandits と同じ語。Reaver も含む |
| kFactionForsworn | 派閥ピッカーのラベル（Hostile 節） | Forsworn | フォースウォーン | ForswornFaction |
| kFactionNecromancers | 派閥ピッカーのラベル（Hostile 節） | Necromancers | 死霊術師 | NecromancerFaction |
| kFactionVampires | 派閥ピッカーのラベル（Hostile 節） | Vampires | 吸血鬼 | VampireFaction |
| kFactionWarlocks | 派閥ピッカーのラベル（Hostile 節） | Hostile mages | 敵対的な魔術師 | WarlockFaction（ゲーム内名と異なる Livery 独自ラベル） |
| kFactionSilverHand | 派閥ピッカーのラベル（Hostile 節） | Silver Hand | シルバーハンド | SilverHandFaction |
| kFactionCultists | 派閥ピッカーのラベル（Hostile 節） | Miraak's cultists | ミラークの信者 | DLC2CultistFaction（Dragonborn.esm） |

## ファイル書き込みの拒否・失敗

<sub>Why a write to outfits.json, chests.json or groups.json was refused or failed, shown in the window and logged.</sub>

### ファイル書き込みの拒否・失敗

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOutfitNameTaken | 名前欄の下の赤文字（Save ページ、Wardrobe 編集）/ 保存失敗時のページの赤いエラー行 | An outfit named \"{0}\" already exists. | 「{0}」という名前の衣装はすでにあります。 | {0} 入力した名前 |
| kOutfitNoLongerExists | ページの赤いエラー行 | The outfit no longer exists. | その衣装はもうありません。 |  |
| kChestNameTaken | 名前欄の下の赤文字（New chest、チェスト編集）/ エラー行 | A chest named \"{0}\" already exists. | 「{0}」という名前のチェストはすでにあります。 | {0} 入力した名前 |
| kChestNoLongerExists | ページの赤いエラー行 | The chest no longer exists. | そのチェストはもうありません。 |  |
| kGroupNameTaken | Groups ページの名前欄の下の赤文字 / エラー行 | A group named \"{0}\" already exists. | 「{0}」という名前のグループはすでにあります。 | {0} 入力した名前 |
| kGroupNoLongerExists | ページの赤いエラー行 | The group no longer exists. | そのグループはもうありません。 |  |
| kGroupOrderMismatch | ページの赤いエラー行 | The groups' order does not match the list. Open the window again. | グループの並び順が一覧と合いません。ウィンドウを開き直してください。 | kSituationOrderMismatch と同形 |
| kFileUnreadable | ページの赤いエラー行 | Livery could not read {0}, so it changes nothing (see Livery.log). | Livery は {0} を読み込めなかったため、何も変更しません（Livery.log を参照）。 | {0} ファイル名（outfits.json など）。ログにも出る |
| kFileNotWritten | ページの赤いエラー行 | Livery could not write {0} (see Livery.log). | Livery は {0} に書き込めませんでした（Livery.log を参照）。 | {0} ファイル名。ログにも出る |
| kCreatedInGame | ページの赤いエラー行 | {0} was created in game and cannot be saved. | {0}はゲーム内で作られたアイテムなので保存できません。 | {0} アイテム名 |
| kNpcOnlyItem | Save ページ・Wardrobe 編集の赤いアイテム行のツールチップ / Create・Update の灰色化理由 / エラー行 | {0} is an NPC-only item and cannot be saved. | {0}はNPC専用のアイテムなので保存できません。 | {0} アイテム名 |

## アイテムの種類、エンチャントの印、アイコンの色

<sub>What the window lists: SkyUI's armor types (the Type column), the enchanted mark's fallback and the outfit icon colours.</sub>

### 防具の種類（Type 列）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kTypeBody | Type 列の値（胴の部位、Body スロット） | Body | 胴 | 単語のみ。部位スロットから決まる（ArmorInfo::TypeOf）。I4 のアイコン規則に種類名があればそちらが優先され、これは代替 |
| kTypeHead | Type 列の値（Head・Hair・LongHair スロット） | Head | 頭 | 単語のみ。同上 |
| kTypeHands | Type 列の値 | Hands | 手 | 単語のみ。同上 |
| kTypeForearms | Type 列の値 | Forearms | 前腕 | 単語のみ。同上 |
| kTypeFeet | Type 列の値 | Feet | 足 | 単語のみ。同上 |
| kTypeCalves | Type 列の値 | Calves | すね | 単語のみ。同上 |
| kTypeShield | Type 列の値 | Shield | 盾 | 単語のみ。同上 |
| kTypeAmulet | Type 列の値 | Amulet | 首飾り | 単語のみ。同上 |
| kTypeRing | Type 列の値 | Ring | 指輪 | 単語のみ。同上 |
| kTypeEars | Type 列の値 | Ears | 耳 | 単語のみ。同上 |
| kTypeCirclet | Type 列の値 | Circlet | サークレット | 単語のみ。同上 |
| kTypeTail | Type 列の値 | Tail | 尻尾 | 単語のみ。同上 |
| kTypeCloak | Type 列の値（Mod スロット 46） | Cloak | マント | 単語のみ。同上 |
| kTypeBack | Type 列の値（Mod スロット 47） | Back | 背中 | 単語のみ。同上 |

### エンチャントの印

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kEnchanted | エンチャントの印のホバー文の代替 | Enchanted | 付呪あり | 単語のみ。エンチャントに説明文も名前もないときだけ表示 |

### アウトフィットアイコンの色（Choose icon の色見本のツールチップ）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kColorBoneWhite | Choose icon の色見本のツールチップ | Bone white | ボーンホワイト | 表示名のみ。outfits.json のキーは別の英語 "bone-white" で、この文字列を変えても影響しない |
| kColorSnowberryRed | Choose icon の色見本のツールチップ | Snowberry red | スノーベリーレッド | 表示名のみ。キーは "snowberry-red"（別途固定） |
| kColorSheogorathPink | Choose icon の色見本のツールチップ | Sheogorath pink | シェオゴラスピンク | 表示名のみ。キーは "sheogorath-pink" |
| kColorDeathbellPurple | Choose icon の色見本のツールチップ | Deathbell purple | デスベルパープル | 表示名のみ。キーは "deathbell-purple" |
| kColorJazbayBlue | Choose icon の色見本のツールチップ | Jazbay blue | ジャズベイブルー | 表示名のみ。キーは "jazbay-blue" |
| kColorColdharbourCyan | Choose icon の色見本のツールチップ | Coldharbour cyan | コールドハーバーシアン | 表示名のみ。キーは "coldharbour-cyan" |
| kColorGlassTeal | Choose icon の色見本のツールチップ | Glass teal | グラスティール | 表示名のみ。キーは "glass-teal" |
| kColorSprigganGreen | Choose icon の色見本のツールチップ | Spriggan green | スプリガングリーン | 表示名のみ。キーは "spriggan-green" |
| kColorLunaYellow | Choose icon の色見本のツールチップ | Luna yellow | ルナイエロー | 表示名のみ。キーは "luna-yellow" |
| kColorDwarvenGold | Choose icon の色見本のツールチップ | Dwarven gold | ドワーフゴールド | 表示名のみ。キーは "dwarven-gold" |
| kColorNordicSilver | Choose icon の色見本のツールチップ（Light 列の白） | Nordic silver | ノルディックシルバー | 表示名のみ。キーは "bone-white-light"（名前と一致しない） |
| kColorSnowberryRedLight | Choose icon の色見本のツールチップ | Snowberry red - Light | スノーベリーレッド（明） | 表示名のみ。キーは "snowberry-red-light" |
| kColorSheogorathPinkLight | Choose icon の色見本のツールチップ | Sheogorath pink - Light | シェオゴラスピンク（明） | 表示名のみ。キーは "sheogorath-pink-light" |
| kColorDeathbellPurpleLight | Choose icon の色見本のツールチップ | Deathbell purple - Light | デスベルパープル（明） | 表示名のみ。キーは "deathbell-purple-light" |
| kColorJazbayBlueLight | Choose icon の色見本のツールチップ | Jazbay blue - Light | ジャズベイブルー（明） | 表示名のみ。キーは "jazbay-blue-light" |
| kColorColdharbourCyanLight | Choose icon の色見本のツールチップ | Coldharbour cyan - Light | コールドハーバーシアン（明） | 表示名のみ。キーは "coldharbour-cyan-light" |
| kColorGlassTealLight | Choose icon の色見本のツールチップ | Glass teal - Light | グラスティール（明） | 表示名のみ。キーは "glass-teal-light" |
| kColorSprigganGreenLight | Choose icon の色見本のツールチップ | Spriggan green - Light | スプリガングリーン（明） | 表示名のみ。キーは "spriggan-green-light" |
| kColorLunaYellowLight | Choose icon の色見本のツールチップ | Luna yellow - Light | ルナイエロー（明） | 表示名のみ。キーは "luna-yellow-light" |
| kColorDwarvenGoldLight | Choose icon の色見本のツールチップ | Dwarven gold - Light | ドワーフゴールド（明） | 表示名のみ。キーは "dwarven-gold-light" |
| kColorAshGrey | Choose icon の色見本のツールチップ（Dark 行の左） | Ash grey | アッシュグレー | 表示名のみ。キーは "bone-white-muted"（名前と一致しない） |
| kColorSnowberryRedDark | Choose icon の色見本のツールチップ | Snowberry red - Dark | スノーベリーレッド（暗） | 表示名のみ。キーは "snowberry-red-dark" |
| kColorSheogorathPinkDark | Choose icon の色見本のツールチップ | Sheogorath pink - Dark | シェオゴラスピンク（暗） | 表示名のみ。キーは "sheogorath-pink-dark" |
| kColorDeathbellPurpleDark | Choose icon の色見本のツールチップ | Deathbell purple - Dark | デスベルパープル（暗） | 表示名のみ。キーは "deathbell-purple-dark" |
| kColorJazbayBlueDark | Choose icon の色見本のツールチップ | Jazbay blue - Dark | ジャズベイブルー（暗） | 表示名のみ。キーは "jazbay-blue-dark" |
| kColorColdharbourCyanDark | Choose icon の色見本のツールチップ | Coldharbour cyan - Dark | コールドハーバーシアン（暗） | 表示名のみ。キーは "coldharbour-cyan-dark" |
| kColorGlassTealDark | Choose icon の色見本のツールチップ | Glass teal - Dark | グラスティール（暗） | 表示名のみ。キーは "glass-teal-dark" |
| kColorSprigganGreenDark | Choose icon の色見本のツールチップ | Spriggan green - Dark | スプリガングリーン（暗） | 表示名のみ。キーは "spriggan-green-dark" |
| kColorLunaYellowDark | Choose icon の色見本のツールチップ | Luna yellow - Dark | ルナイエロー（暗） | 表示名のみ。キーは "luna-yellow-dark" |
| kColorDwarvenGoldDark | Choose icon の色見本のツールチップ | Dwarven gold - Dark | ドワーフゴールド（暗） | 表示名のみ。キーは "dwarven-gold-dark" |
| kColorEbonyBlack | Choose icon の色見本のツールチップ（Muted 行の左） | Ebony black | （未訳） | 表示名のみ。キーは "ink-black"（名前と一致しない） |
| kColorSnowberryRedMuted | Choose icon の色見本のツールチップ | Snowberry red - Muted | スノーベリーレッド（くすみ） | 表示名のみ。キーは "snowberry-red-muted" |
| kColorSheogorathPinkMuted | Choose icon の色見本のツールチップ | Sheogorath pink - Muted | シェオゴラスピンク（くすみ） | 表示名のみ。キーは "sheogorath-pink-muted" |
| kColorDeathbellPurpleMuted | Choose icon の色見本のツールチップ | Deathbell purple - Muted | デスベルパープル（くすみ） | 表示名のみ。キーは "deathbell-purple-muted" |
| kColorJazbayBlueMuted | Choose icon の色見本のツールチップ | Jazbay blue - Muted | ジャズベイブルー（くすみ） | 表示名のみ。キーは "jazbay-blue-muted" |
| kColorColdharbourCyanMuted | Choose icon の色見本のツールチップ | Coldharbour cyan - Muted | コールドハーバーシアン（くすみ） | 表示名のみ。キーは "coldharbour-cyan-muted" |
| kColorGlassTealMuted | Choose icon の色見本のツールチップ | Glass teal - Muted | グラスティール（くすみ） | 表示名のみ。キーは "glass-teal-muted" |
| kColorSprigganGreenMuted | Choose icon の色見本のツールチップ | Spriggan green - Muted | スプリガングリーン（くすみ） | 表示名のみ。キーは "spriggan-green-muted" |
| kColorLunaYellowMuted | Choose icon の色見本のツールチップ | Luna yellow - Muted | ルナイエロー（くすみ） | 表示名のみ。キーは "luna-yellow-muted" |
| kColorDwarvenGoldMuted | Choose icon の色見本のツールチップ | Dwarven gold - Muted | ドワーフゴールド（くすみ） | 表示名のみ。キーは "dwarven-gold-muted" |

## キャラクターについての行と、操作が行われなかった理由

<sub>What the window is told about the character (the line under their name, who uses an outfit) and why an action it asked for did not happen. A summary sentence's values: {0} the outfit, {1} the situation, {2} the Gap texts after it.</sub>

### キャラクターの状態

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kNpc | 名前の無い NPC の代替名 | NPC | NPC | キャラ名が入る全ての {0}（見出し、HUD、対象ドロップダウン） |
| kSummaryNotDressed | Dress ページ見出し下のサブタイトル（NPC のみ） | Not dressed by Livery right now. | 今は Livery で着替えていません。 |  |
| kSummaryNotDressedUntilNearby | ↑同（遠くの NPC、着替え待ち） | Not dressed by Livery until they are next nearby. | 次に近くに来るまで Livery で着替えません。 |  |
| kSummaryDressed | ↑同（保存済み衣装でないアイテムを着せているとき） | Dressed by Livery{0}. | Livery で着替えています{0}。 | {0} Gap 断片（", 1 item not worn" など）か空。文末のピリオドはこちら側 |
| kSummaryWearingAs | ↑同（デフォルトの衣装） | Wearing {0} as {1}{2}. | {1}として{0}を着ています{2}。 | {0} 衣装名（アイコン付き、重ね着時は kOutfitOver）、{1} Default、{2} Gap 断片か空 |
| kSummaryWearingFor | ↑同（シチュエーションの衣装） | Wearing {0} for {1}{2}. | {1}用に{0}を着ています{2}。 | {1} シチュエーション名 |
| kSummaryAssignedAs | ↑同（デフォルト、未着用アイテムあり） | Assigned {0} as {1}{2}. | {1}として{0}を割り当てています{2}。 | 同上 |
| kSummaryAssignedFor | ↑同（シチュエーション、未着用アイテムあり） | Assigned {0} for {1}{2}. | {1}用に{0}を割り当てています{2}。 | 同上 |
| kSummaryPreviewingOn | ↑同（グループ対象: 視界内のキャラクターでプレビュー中、単独行） | Previewing on {0} | {0}でプレビュー中 | {0} キャラクター名。ピリオドなし。次の行は kSummaryWearingAs / For か下の理由 |
| kSummaryGroupNoOutfits | ↑の次の行（グループに衣装が 1 つもない） | This group has no outfits yet. | このグループにはまだ衣装が設定されていません。 |  |
| kSummaryGroupNotLoaded | ↑同（選ばれた衣装のアイテムがすべて未ロード） | {0}'s items are from plugins that are not loaded. | {0}のアイテムは、読み込まれていないプラグインのものです。 | {0} 衣装名 |
| kSummaryGroupNoDefault | ↑同（シチュエーション機能オフ、デフォルトなし） | Not dressed by Livery. This group has no Default outfit. | Livery で着替えていません。このグループにはデフォルトの衣装がありません。 |  |
| kSummaryGroupNotDressed | ↑同（今のシチュエーションに衣装なし） | Not dressed by Livery for the current situation. | 現在のシチュエーションでは Livery で着替えていません。 |  |
| kGapNotWornOne | サマリー文の {2}（kSummaryDressed では {0}）に入る断片 | , {0} item not worn | （着ていないアイテム {0}個） | 先頭の ", " 込み。{0} は 1。他の Gap 断片と連結される |
| kGapNotWornMany | 同上 | , {0} items not worn | （着ていないアイテム {0}個） | {0} 個数 |
| kGapExtraOne | 同上 | , {0} extra item worn | （ほかに着ているアイテム {0}個） | {0} は 1 |
| kGapExtraMany | 同上 | , {0} extra items worn | （ほかに着ているアイテム {0}個） | {0} 個数 |
| kGapUntilNearby | 同上、Gap 断片の後ろ |  until they are next nearby | （次に近くに来るまで） | 先頭スペース込み |
| kSummarySaveOnly | Dress ページ見出し下のサブタイトル（保存のみの NPC） | {0} dresses as they please. You can save what they wear, but not change it. | {0}は好きな服を着ています。着ているものは保存できますが、変えられません。 | {0} NPC 名。2 文 |
| kUsedByLine | Wardrobe の Remove ポップアップ「Used by:」下の箇条書き行 | {0}: {1} | {0}: {1} | {0} キャラ名（または FormID）、{1} 行名を kListSeparator で連結 |
| kNewOutfitName | Save ページ Create タブの名前欄の初期値 | New Outfit {0} | 新しい衣装 {0} | {0} 3 桁の連番 |
| kPreviewCharacterGone | Live Preview の灰色化理由（ツールチップ）/ 開始失敗時のエラー行 | Preview off: the character is gone. | プレビュー終了: キャラクターがいなくなりました。 |  |
| kNoLongerHere | ページの赤いエラー行 | {0} is no longer here. | {0}はもうここにいません。 | {0} キャラクター名 |
| kPreviewFar | Live Preview チェックボックスの灰色化理由（ツールチップ） | {0} is too far away to preview. | {0}は遠すぎるため、プレビューできません。 | {0} キャラクター名 |

## HUD メッセージ

<sub>HUD messages, each a whole sentence with "Livery" in it. An outfit update's values: {0} its name, {1} its items, {2} those from plugins not loaded, {3} its old name; a move's: {0} the items moved, {1} those ticked, {2} the character, {3} the items not moved.</sub>

### HUD: 衣装の保存・更新

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudSaved | HUD: Save ページの Create / Create and Apply で衣装を保存したとき | Livery: saved {0} ({1} items). | Livery: {0}を保存しました（アイテム {1}個）。 | {0} 衣装名（引用符なし）、{1} アイテム数。 |
| kHudUpdated | HUD: Update タブ / Wardrobe ページの Save・Apply で既存の衣装を更新したとき | Livery: updated {0} ({1} items). | Livery: {0}を更新しました（アイテム {1}個）。 | {0} 衣装名、{1} アイテム数。 |
| kHudUpdatedUnloaded | 同（読み込まれていないプラグインのアイテムがあるとき） | Livery: updated {0} ({1} items); {2} items from plugins that are not loaded stay in it. | Livery: {0}を更新しました（アイテム {1}個）。読み込まれていないプラグインのアイテム {2}個はそのまま残ります。 | {2} その数。 |
| kHudUpdatedRenamed | 同（改名したとき） | Livery: updated {0}, renamed from {3} ({1} items). | Livery: {3}を{0}に改名して更新しました（アイテム {1}個）。 | {3} 旧名。 |
| kHudUpdatedRenamedUnloaded | 同（改名 + 未読み込みアイテムあり） | Livery: updated {0}, renamed from {3} ({1} items); {2} items from plugins that are not loaded stay in it. | Livery: {3}を{0}に改名して更新しました（アイテム {1}個）。読み込まれていないプラグインのアイテム {2}個はそのまま残ります。 |  |

### HUD: アイテムの移動

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudMoved | HUD: Dress ページ Apply で自分の所持品から NPC にアイテムを移したとき（Move items 設定オン） | Livery: moved {0} of {1} items from you to {2}. | Livery: アイテム {1}個中{0}個をあなたから{2}に移しました。 | {0} 移した数、{1} チェックした数、{2} NPC 名（名前がなければ kHudThem）。 |
| kHudMovedNotAll | 同（移せなかったものがあるとき） | Livery: moved {0} of {1} items from you to {2}; not moved: {3}. | Livery: アイテム {1}個中{0}個をあなたから{2}に移しました。移せなかったもの: {3}。 | {3} 移せなかったアイテム名を kListSeparator で並べたリスト。 |
| kHudThem | kHudMoved の {2} の代用語（NPC に名前がないとき） | them | 相手 | 断片: "...from you to them." に入る。 |

### HUD: 削除・チェスト

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudRemovedOutfit | HUD: Wardrobe ページ Remove で衣装を削除したとき | Livery: removed \"{0}\". | Livery: 「{0}」を削除しました。 | {0} 衣装名（引用符は文字列側）。 |
| kHudRemovedOutfitFrom | 同（着せていたキャラクターがいたとき） | Livery: removed \"{0}\"; cleared from {1} characters. | Livery: 「{0}」を削除し、{1}人のキャラクターから外しました。 | {1} その人数。 |
| kHudCreatedChest | HUD: Chests ページ New chest ポップアップの Create | Livery: created the chest \"{0}\". | Livery: チェスト「{0}」を作りました。 | {0} チェスト名。 |
| kHudRemovedChest | HUD: チェストエディタの Remove を確定したとき | Livery: removed the chest \"{0}\". | Livery: チェスト「{0}」を削除しました。 | {0} チェスト名。 |

### HUD: 拒否・状態

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudNotReady | HUD: ホットキーを押したが Livery が未初期化（セーブ未ロードなど） | Livery is not ready. | Livery はまだ準備ができていません。 |  |
| kHudWindowUnavailable | HUD: ホットキーを押したがオーバーレイが使えない（VR / ImGui 初期化失敗） | Livery: the window is not available. | Livery: ウィンドウを開けません。 |  |
| kHudNoChildren | HUD: 子どもの NPC にホットキーを押したとき | Livery: children are not supported. | Livery: 子どもには使えません。 |  |
| kHudOwnWardrobe | HUD: 設定でアクセスが無効な NPC にホットキーを押したとき | Livery: {0} keeps their own wardrobe (see Settings). | Livery: {0}は自分の服を着ます（設定を参照）。 | {0} NPC 名（なければ kNpc "NPC"）。"Settings" は SKSE Menu Framework の設定ページ。 |
| kHudLoadSaveFirst | HUD: 設定ページの Release everyone を、セーブ未ロードかウィンドウが開いたまま押したとき | Livery: load a save and close the window first. | Livery: セーブデータをロードし、ウィンドウを閉じてからにしてください。 |  |
| kHudUninstallMode | HUD: Livery.ini [Uninstall] ReleaseEveryone=1 のとき、セーブをロードするたび | Livery: uninstall mode is on (Livery.ini: [Uninstall] ReleaseEveryone=1). | Livery: アンインストールモードがオンです（Livery.ini: [Uninstall] ReleaseEveryone=1）。 |  |

## HUD メッセージ（着せ替え）

<sub>HUD messages about a dressing. Whole sentences where one says it all; the others are built from a main clause ("Livery: Lydia now wears "Noble Robes" for Town"), notes that take the sentence so far as {0} and add to it (NoteNotCarried, NoteRefused: {1} item names; NoteJoin: {1} a Fallback clause or the next Part) and End, which closes it. In a main clause {0} is the character, {1} the situation, or {1} the outfit (QuotedName, OutfitGone or DefaultItems) and {2} the situation. A Fallback clause says why a situation's outfit gave way to the Default: {0} the outfit, {1} the situation, {2} the character. A Part is one change to who wears what for which situations: {0} the outfit and {1} the situations, NoOutfit's {0} the situations; ChangeHead takes the character and the parts joined, and DressedNow, DressedNowFor ({1} the situation), DressedLater and OwnClothesNow add what they wear after it.</sub>

### HUD：状況の切り替え（文全体。設定 Notify situation changes が On のとき。グループのメンバーには出ない）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudYouWearOwn | HUD（状況の切り替え、プレイヤー） | Livery: you now wear your own clothes. | Livery: あなたは自分の服に着替えました。 | 文全体。着せる物がなくなり自分の服に戻ったとき |
| kHudWearsOwn | HUD（状況の切り替え、NPC） | Livery: {0} now wears their own clothes. | Livery: {0}は自分の服に着替えました。 | 文全体。{0} キャラクター名 |
| kHudYouWearDefault | HUD（状況の切り替え、プレイヤー） | Livery: you now wear the default outfit. | Livery: あなたはデフォルトの衣装に着替えました。 | 文全体。デフォルトに戻り、レイヤーなし |
| kHudWearsDefault | HUD（状況の切り替え、NPC） | Livery: {0} now wears the default outfit. | Livery: {0}はデフォルトの衣装に着替えました。 | 文全体。{0} キャラクター名 |
| kHudYouWearFor | HUD（状況の切り替え、プレイヤー） | Livery: you now wear {1} for {2}. | Livery: あなたは{1}に着替えました（{2}）。 | 文全体。{0} は使わない、{1} アウトフィット（kQuotedName の引用名、または kOutfitOver の「"Cloak" over "Guard"」）、{2} 状況名 |
| kHudWearsFor | HUD（状況の切り替え、NPC） | Livery: {0} now wears {1} for {2}. | Livery: {0}は{1}に着替えました（{2}）。 | 文全体。{0} キャラクター名、{1} アウトフィット（kQuotedName または kOutfitOver）、{2} 状況名 |
| kHudYouWearNow | HUD（状況の切り替え、プレイヤー） | Livery: you now wear {1}. | Livery: あなたは{1}に着替えました。 | 文全体。レイヤーを着ていてデフォルトか自分の服の上のとき。{1} kOutfitOver の文 |
| kHudWearsNow | HUD（状況の切り替え、NPC） | Livery: {0} now wears {1}. | Livery: {0}は{1}に着替えました。 | 文全体。{0} キャラクター名、{1} kOutfitOver の文 |

### HUD：フォールバック節（状況のアウトフィットが着られずデフォルトになった理由。断片）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudFallbackNotLoaded | HUD（状況の切り替え／Apply の末尾） | no item of {0} for {1} is loaded | {0}（{1}）のアイテムはどれも読み込まれていません | 断片（Livery: もピリオドもなし）。{0} 引用名のアウトフィット、{1} 状況名。単独なら kHudFallbackAlone に入り、Apply 後なら kHudNoteJoin の {1} として主節＋注記の後に続く |
| kHudFallbackNotCarried | HUD（同上、プレイヤーのみ） | you carry none of the items of {0} for {1} | {0}（{1}）のアイテムをあなたはひとつも持っていません | 断片。{0} アウトフィット、{1} 状況名。所持していないだけで拒否なしのとき |
| kHudFallbackRefusedYou | HUD（同上、プレイヤーのみ） | none of the items of {0} for {1} could be put on you | {0}（{1}）のアイテムはどれもあなたに着せられませんでした | 断片。{0} アウトフィット、{1} 状況名 |
| kHudFallbackRefused | HUD（同上、NPC） | none of the items of {0} for {1} could be put on {2} | {0}（{1}）のアイテムはどれも{2}に着せられませんでした | 断片。{0} アウトフィット、{1} 状況名、{2} キャラクター名 |
| kHudFallbackAlone | HUD（状況の切り替え） | Livery: {0} | Livery: {0} | 枠。{0} 上のフォールバック節。この後 kHudEnd でピリオドが付く |

### HUD：Dress ページの Apply（文全体。何も着替えなかったとき／3D 未ロードの NPC）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudWillWearDefault | HUD（Dress ページの Apply） | Livery: {0} will wear these by default; dressed now. | Livery: {0}のデフォルトにしました。今の衣装はそのままです。 | 文全体。{0} キャラクター名（プレイヤーも名前）。状況のアウトフィットを着たままで新しいデフォルトは待つ場合 |
| kHudWillWearDefaultFor | HUD（Dress ページの Apply） | Livery: {0} will wear these by default; dressed now for {1}. | Livery: {0}のデフォルトにしました。今は{1}用の衣装を着ています。 | 文全体。{0} キャラクター名、{1} いま着ている状況名 |
| kHudWillWearDefaultAway | HUD（Dress ページの Apply、3D 未ロードの NPC） | Livery: {0} will wear these by default; dressed when they are next nearby. | Livery: {0}のデフォルトにしました。次に近くに来たときに着替えます。 | 文全体。{0} キャラクター名 |

### HUD：Dress ページの Apply（主節。後ろに注記と kHudEnd が付く）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|

### HUD：着直し（Wardrobe で更新した着用中アウトフィット、レイヤーだけの変更、ウィンドウを閉じたときの保留分。主節）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudWearsOutfit | HUD（着直し、デフォルトを着ているとき） | Livery: {0} now wears {1} | Livery: {0}は{1}に着替えました | 主節。{0} キャラクター名（プレイヤーも名前）、{1} 引用名のアウトフィット／kOutfitOver の文／kHudDefaultItems。後に注記と kHudEnd |
| kHudWearsOutfitFor | HUD（着直し、状況のアウトフィット） | Livery: {0} now wears {1} for {2} | Livery: {0}は{1}に着替えました（{2}） | 主節。{0} キャラクター名、{1} 同上、{2} 状況名。後に注記と kHudEnd |
| kHudDefaultItems | HUD（着直し） | the default items | デフォルトのアイテム | 断片。kHudWearsOutfit／kHudWearsOutfitFor の {1} と、kOutfitOver の下側（レイヤーの下）に入る |
| kHudOwnClothes | HUD（着直し、着せる物がなくなったとき） | Livery: {0}: own clothes now | Livery: {0}: 自分の服に戻りました | 主節。{0} キャラクター名。後に注記と kHudEnd |

### HUD：注記と終止（文の組み立て部品）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudNoteNotCarried | HUD（Apply／着直し） | {0}; not carried: {1} | {0}。持っていないもの: {1} | {0} ここまでの文、{1} 所持していないアイテム名（kListSeparator 区切り） |
| kHudNoteRefused | HUD（Apply／着直し） | {0}; could not be put on: {1} | {0}。着せられなかったもの: {1} | {0} ここまでの文、{1} 装備できなかったアイテム名（kListSeparator 区切り）。kHudNoteNotCarried の後 |
| kHudNoteJoin | HUD（Apply／着直し／行の変更） | {0}; {1} | {0}。{1} | {0} ここまでの文、{1} フォールバック節、または kHudChangeHead の次の Part（kHudPartFor／NoOutfit／NoLonger） |
| kHudEnd | HUD（組み立てた文の最後） | {0}. | {0}。 | {0} 文全体。末尾のピリオドだけを足す |

### HUD：行の変更（Wardrobe ページの Apply、Create and Apply、Dress ページの再 Apply）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudChangeHead | HUD（行の変更） | Livery: {0}: {1} | Livery: {0}: {1} | 頭。{0} キャラクター名、{1} kHudNoteJoin でつないだ Part。後に kHudDressedNow／DressedNowFor／OwnClothesNow（3D 未ロードなら kHudDressedLater）、注記、kHudEnd |
| kHudPartFor | HUD（行の変更の Part） | {0} for {1} | {0}を{1}用に設定 | 断片。{0} 引用名のアウトフィット、{1} 状況名（kListSeparator 区切り） |
| kHudPartNoOutfit | HUD（行の変更の Part） | no outfit for {0} any more | {0}用の衣装はなし | 断片。{0} アウトフィットがなくなった状況名（区切りあり） |
| kHudPartNoLonger | HUD（行の変更の Part） | {0} no longer for {1} | {0}を{1}用から解除 | 断片。{0} 引用名のアウトフィット、{1} ランダム行で他のアウトフィットが残る状況名 |
| kHudDressedNow | HUD（行の変更、デフォルトを着たとき） | {0}. Dressed now | {0}。着替えました | {0} kHudChangeHead の文。ピリオドを含み、その後に新しい文が始まる。後に注記と kHudEnd |
| kHudDressedNowFor | HUD（行の変更、状況のアウトフィットを着たとき） | {0}. Dressed now for {1} | {0}。{1}用に着替えました | {0} kHudChangeHead の文、{1} 状況名。後に注記と kHudEnd |
| kHudDressedLater | HUD（行の変更、3D 未ロードの NPC） | {0}. Dressed when they are next nearby | {0}。次に近くに来たときに着替えます | {0} kHudChangeHead の文。後に kHudEnd のみ |
| kHudOwnClothesNow | HUD（行の変更、着せる物がなくなったとき） | {0}. Own clothes now | {0}。自分の服に戻りました | {0} kHudChangeHead の文。後に注記と kHudEnd |

### HUD：着せられない相手（Apply／着直し）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudChildrenNotDressed | HUD（子供への Apply） | Livery: children cannot be dressed. | Livery: 子どもは着替えさせられません。 | 文全体 |
| kHudDead | HUD（死んだ相手への Apply／着直し） | Livery: {0} is dead. | Livery: {0}は死亡しています。 | 文全体。{0} キャラクター名 |

### HUD：Release everyone／Restore Outfit

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudReleased | HUD（設定ページの Release everyone、INI のアンインストールモード） | Livery: released {0} characters. | Livery: {0}人のキャラクターを対象外にしました。 | 文全体。{0} 解放した人数 |
| kHudReleasedSome | HUD（同上、届かない人がいたとき） | Livery: released {0} of {1} characters; the others are out of reach and keep their items. | Livery: {1}人中{0}人のキャラクターを対象外にしました。残りは近くにいないため、アイテムはそのままです。 | 文全体。{0} 解放した人数、{1} 全人数 |
| kHudNoLongerDressingYou | HUD（Dress ページの Restore Outfit、プレイヤー） | Livery: no longer dressing you. | Livery: あなたを対象外にしました。 | 文全体 |
| kHudRestored | HUD（Dress ページの Restore Outfit、NPC） | Livery: restored {0}'s original outfit. | Livery: {0}を元の衣装に戻しました。 | 文全体。{0} キャラクター名。所有格の 's が文字列側に付く |

### HUD：状況・グループの作成／削除

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kHudCreatedSituation | HUD（New situation の Create、Duplicate Situation） | Livery: created the situation \"{0}\". | Livery: シチュエーション「{0}」を作りました。 | 文全体。{0} 状況名（引用符は文字列側） |
| kHudRemovedSituation | HUD（Remove Situation の確認後） | Livery: removed the situation \"{0}\". | Livery: シチュエーション「{0}」を削除しました。 | 文全体。{0} 状況名 |
| kHudRemovedSituationFrom | HUD（同上、行に持つ人がいたとき） | Livery: removed the situation \"{0}\"; cleared from {1} characters. | Livery: シチュエーション「{0}」を削除し、{1}人のキャラクターから外しました。 | 文全体。{0} 状況名、{1} 行から外したキャラクター数 |
| kHudRestoredPresets | HUD（Situations ページの Restore Presets） | Livery: restored the preset situations. | Livery: プリセットのシチュエーションを元に戻しました。 | 文全体 |
| kHudCreatedGroup | HUD（New group の Create） | Livery: created the group \"{0}\". | Livery: グループ「{0}」を作成しました。 | 文全体。{0} グループ名 |
| kHudRemovedGroup | HUD（Groups ページの Remove の確認後） | Livery: removed the group \"{0}\". | Livery: グループ「{0}」を削除しました。 | 文全体。{0} グループ名 |
| kHudRestoredGroupPresets | HUD（Groups ページの Restore Presets） | Livery: restored the preset groups. | Livery: プリセットグループを復元しました。 | 文全体 |

### キー名

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kKeyNumber | 設定ページのホットキー表示の代替 | Key {0} | キー {0} | {0} スキャンコードの数字。Windows がキー名を返さないときだけ。修飾キーとは " + " でつながる |

## 設定ページ（SKSE Menu Framework）

<sub>The settings page on SKSE Menu Framework, drawn in the framework's font (Settings.cpp draws it in English while that font lacks the language's letters). Its tooltips end in kSetDefault's line after a blank one. LanguageName is the language's name in English letters, for kSetFontHint, which is always shown in English.</sub>

### ページ全体（言語・共通語）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kLanguageName | ページ上部の注記 kSetFontHint の {0} | English | Japanese | 言語名を英字で書く値（Japanese）。フォント注記は常に英語表示なので、この値だけが翻訳側の言語を名乗る。文ではなく語。 |
| kSetFontHint | ページ最上部の注記（フォント未対応時） | To show this page in {0}, turn on {0} in the font settings of SKSE Menu Framework. | このページを{0}で表示するには、SKSE Menu Framework のフォント設定で {0} をオンにしてください。 | 常に英語で表示（Strings::English）。{0} = kLanguageName。一文。SKSE Menu Framework の名前はそのまま。 |
| kSetDefault | 各ツールチップ末尾の Default 行 | Default: {0} | デフォルト: {0} | {0} = 既定値（ON / OFF / None / Shift + V / ドロップダウンの選択肢名）。空行のあとに置かれる断片。 |
| kSetOn | Default 行の値 | ON | オン | kSetDefault の {0}。オン既定のチェックボックスのツールチップに入る。語のみ。 |
| kSetOff | Default 行の値 | OFF | オフ | kSetDefault の {0}。オフ既定のチェックボックスのツールチップに入る。語のみ。 |
| kSetNone | General: コントローラーのドロップダウンの選択肢 | None | なし | 「なし」の選択肢と、その Default 行の値を兼ねる。[Hotkey] Gamepad / GamepadModifier = 0。 |
| kNo | 確認ポップアップのボタン（3 か所） | No | いいえ | Restore default settings / Release everyone / Restore original palette の No。Yes は共通語 kYes。 |

### セクション見出し

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSetGeneral | セクション見出し（最上段） | General | 全般 | ホットキー、通知、空いた部位の装備が入る。 |
| kSetImmersion | セクション見出し（3 段目） | Immersion | イマージョン | NPC へのアクセス 3 行、NPC の反応、アイテム転送、所持品のみ。 |
| kSetWindow | セクション見出し（4 段目） | Window | ウィンドウ | ライブプレビュー、カメラ速度、所持品一覧、部位列。 |
| kSetSystem | セクション見出し（最下段） | System | システム | Restore default settings と Release everyone のボタン。 |
| kSetOptionalFeatures | セクション見出し（2 段目） | Optional Features | 追加機能 | 先頭に Enable situations（既定オン）、続いて既定オフの機能のチェックボックス 4 つ。 |

### General：ホットキーと通知

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSetHotkey | General: キー選択ボタンの前のラベル | Hotkey | ホットキー | ボタンの文字は現在のキー名（例 Shift + V）か kSetPressKey。[Hotkey] Key / Modifier。 |
| kSetPressKey | General: ホットキー選択中のボタンの文字 | Press a key (Esc cancels) | キーを押してください（Esc で取り消し） | キー待ちの間だけボタンに出る。Esc の表記はそのまま。 |
| kSetHotkeyTip | ↑ のツールチップ | Opens Livery for the NPC under your crosshair, or for yourself if no NPC is targeted. | 照準を合わせた NPC の Livery を開きます。何も狙っていなければ自分の Livery を開きます。 | 一文。Default 行は固定の「Shift + V」（英語のまま）。INI の [Hotkey] Key コメント 1 行目と同文。 |
| kSetControllerHotkey | General: コントローラー 2 ドロップダウンの前のラベル | Controller hotkey | コントローラーのホットキー | コントローラー有効時のみ表示。[Hotkey] GamepadModifier + Gamepad。 |
| kSetControllerTip | ↑ 両ドロップダウンのツールチップ | Opens Livery from your controller, as the hotkey does.⏎ The first list is a button to hold with it. | ホットキーと同じく、コントローラーから Livery を開きます。⏎ 左のリストは、同時に押し続けるボタンです。 | 2 文、⏎  区切り。「hotkey」は上の kSetHotkey を指す。Default 行 = kSetNone。 |
| kPadStart | コントローラードロップダウンの選択肢 | Start | スタート | ボタン名。他の LB / RB / A など は英語固定。 |
| kPadBack | コントローラードロップダウンの選択肢 | Back | バック | 同上。 |
| kPadUp | コントローラードロップダウンの選択肢 | D-pad Up | 十字キー上 | 同上。 |
| kPadDown | コントローラードロップダウンの選択肢 | D-pad Down | 十字キー下 | 同上。 |
| kPadLeft | コントローラードロップダウンの選択肢 | D-pad Left | 十字キー左 | 同上。 |
| kPadRight | コントローラードロップダウンの選択肢 | D-pad Right | 十字キー右 | 同上。幅は「D-pad Right」に合わせてある。 |
| kSetSituationNotifications | General: チェックボックスのラベル | Show situation notifications | シチュエーションの通知 | [Situations] NotifyChanges。既定オフ。 |
| kSetSituationNotificationsTip | ↑ のツールチップ | Notifies you when a character changes outfit as a situation starts or ends. | シチュエーションの始まりや終わりでキャラクターの衣装が変わると通知します。 | 一文。Default 行 = kSetOff。 |

### Optional Features

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSetEnableChests | Optional Features: チェックボックスのラベル | Enable chests | チェスト | [Window] ItemChests。既定オフ。 |
| kSetEnableChestsTip | ↑ のツールチップ | Adds a Chests tab to Livery.⏎ Each chest can hold any number of items, including several for the same slot.⏎ Load a chest on the Dress page to choose between variants. | Livery にチェストのタブを加えます。⏎ チェストには、同じ部位のものも含めていくつでもアイテムを入れられます。⏎ 着替えページでチェストを読み込むと、候補から選べます。 | 3 文、⏎  区切り。Chests タブ名 = kPageChests、Dress ページ名 = kPageDress と一致させる。Default 行 = kSetOff。 |
| kSetEnableCustomSituations | Optional Features: チェックボックスのラベル | Enable custom situations | カスタムシチュエーション | [Window] CustomSituations。既定オフ。 |
| kSetEnableCustomSituationsTip | ↑ のツールチップ | Lets you create your own situations and edit the preset ones' conditions.⏎ Situations you made stay in use while this is off. | 自分でシチュエーションを作り、プリセットのシチュエーションの条件も編集できるようにします。⏎ オフにしても、作ったシチュエーションはそのまま使われます。 | 2 文。オフ時の挙動を本文 2 文目で述べる（Off: 行なし）。Default 行 = kSetOff。 |
| kSetEnableNpcGroups | Optional Features: チェックボックスのラベル | Enable NPC groups | NPC グループ | [Window] NpcGroups。既定オフ。オフだと下の Include hostile がグレー。 |
| kSetEnableNpcGroupsTip | ↑ のツールチップ | Assign outfits to entire groups of NPCs, such as guards or bandits.⏎ Adds a Groups tab to Livery.⏎ ⏎ Off: NPCs return to their original outfits. Your groups are kept. | 衛兵や山賊など、グループの条件に合うすべての NPC に衣装を割り当てます。⏎ Livery にグループタブが追加されます。⏎ ⏎ オフ: NPC は元の衣装に戻ります。グループの設定は保持されます。 | 2 文 + 空行 + Off: 行。Groups タブ名 = kPageGroups と一致。Default 行 = kSetOff。 |
| kSetIncludeHostile | Optional Features: 字下げチェックボックスのラベル | Include hostile NPCs | 敵対的な NPC を含める | [Window] HostileGroups。NPC groups がオフの間はグレー。 |
| kSetIncludeHostileTip | ↑ のツールチップ | Allows groups to dress NPCs belonging to hostile factions, such as bandits, Forsworn and necromancers.⏎ ⏎ Off: These NPCs are excluded from all groups. | 山賊、フォースウォーン、死霊術師など、敵対勢力に属する NPC もグループによる着替えの対象にします。⏎ ⏎ オフ: これらの NPC は、すべてのグループの着替え対象から除外されます。 | 一文 + 空行 + Off: 行。Default 行 = kSetOff。 |

### General：空いた部位の装備

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSetUnusedSlots | General: ドロップダウンの前のラベル | Gear in unused slots | 空いた部位の装備 | [General] UnusedSlots。3 択。 |
| kSetAllowAll | ↑ ドロップダウンの選択肢 | Allow all | すべて許可 | INI 値 All。kSetUnusedSlotsTip の {0} に引用符付きで入る。 |
| kSetExceptHeadgear | ↑ ドロップダウンの選択肢（既定） | Except headgear | 頭装備以外 | INI 値 ExceptHeadgear。kSetUnusedSlotsTip の {1} と Default 行の値。 |
| kSetBlockAll | ↑ ドロップダウンの選択肢 | Block all | すべて禁止 | INI 値 OutfitOnly。 |
| kSetUnusedSlotsTip | ↑ のツールチップ | Controls whether NPCs can equip extra gear in slots their Livery outfit leaves empty.⏎ For example, with \"{0}\" they can wear a helmet you give them if the outfit has no headgear.⏎ Their original outfit never goes back on.⏎ ⏎ \"{1}\" blocks helmets, hoods, and circlets. | Livery の衣装が使わない部位に、NPC がほかの装備を着けられるかを決めます。⏎ たとえば「{0}」なら、衣装に頭装備がないとき、渡した兜をかぶります。⏎ 元の衣装に戻ることはありません。⏎ ⏎ 「{1}」は兜、フード、サークレットを着けさせません。 | {0} = kSetAllowAll、{1} = kSetExceptHeadgear（コードで " " に囲まれる）。3 文 + 空行 + 1 文。Default 行 = kSetExceptHeadgear。 |

### Immersion

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSetFollowers | Immersion: アクセス 1 行目のラベル | Followers and spouse | フォロワーと伴侶 | [General] FollowersAndSpouse。既定 Full。ラベル 3 つは右寄せで幅を揃える。 |
| kSetFollowersWho | ↑ ドロップダウンのツールチップ 1 段目 | Your followers and spouse.⏎ You can always open Livery for yourself. | あなたのフォロワーと伴侶。⏎ 自分の Livery はいつでも開けます。 | 2 文。続いて空行 + kSetAccessHelp + 空行 + Default 行（Full management）。 |
| kSetFriends | Immersion: アクセス 2 行目のラベル | Friends | 友人 | [General] Friends。既定 SaveOnly。 |
| kSetFriendsWho | ↑ ドロップダウンのツールチップ 1 段目 | NPCs who count you as a friend or better. | あなたを友人以上と見なしている NPC。 | 一文。Default 行 = Save only。 |
| kSetOtherNpcs | Immersion: アクセス 3 行目のラベル | Other NPCs | ほかの NPC | [General] OtherNPCs。既定 Off。 |
| kSetOtherNpcsWho | ↑ ドロップダウンのツールチップ 1 段目 | Every other adult NPC. | ほかのすべての大人の NPC。 | 一文。Default 行 = Disabled。 |
| kSetFullManagement | アクセスドロップダウンの選択肢 | Full management | すべて | INI 値 Full。kSetAccessHelp の 1 行目と Default 行に同じ語で出る。 |
| kSetSaveOnly | アクセスドロップダウンの選択肢 | Save only | 保存のみ | INI 値 SaveOnly。kSetAccessHelp 2 行目と一致させる。 |
| kSetDisabled | アクセスドロップダウンの選択肢 | Disabled | 無効 | INI 値 Off。kSetAccessHelp 3 行目と一致させる。 |
| kSetAccessHelp | アクセス 3 行共通のツールチップ 2 段目 | Full management: you can dress them.⏎ Save only: you can save what they wear as an outfit.⏎ Disabled: the hotkey does nothing on them. | すべて: 着替えさせられます。⏎ 保存のみ: 着ているものを衣装として保存できます。⏎ 無効: ホットキーは何もしません。 | 3 行、各行「選択肢名: 説明」。選択肢名は kSetFullManagement / kSetSaveOnly / kSetDisabled と一致必須。「them」= その行の NPC。 |
| kSetNpcReaction | Immersion: チェックボックスのラベル | NPC reaction | NPC の反応 | [General] NpcReaction。既定オン。 |
| kSetNpcReactionTip | ↑ のツールチップ | With Live Preview on, the NPC turns toward you and greets you when the window opens. | ライブプレビューがオンのとき、ウィンドウを開くと NPC がこちらを向いて挨拶します。 | 一文。Live Preview = 共通語の表記と一致。Default 行 = kSetOn。 |
| kSetTransfer | Immersion: チェックボックスのラベル | Transfer items to NPCs | NPC にアイテムを渡す | [Transfer] MoveFromPlayer。既定オン。 |
| kSetTransferTip | ↑ のツールチップ | On Apply, transfers items from your inventory to the NPC, preserving enchantments and tempering.⏎ ⏎ Off: the NPC receives plain copies, and you keep yours. | 適用すると、あなたの所持品のアイテムを NPC に移します。付呪や強化はそのままです。⏎ ⏎ オフ: NPC には素の複製が渡り、あなたの分は手元に残ります。 | 一文 + 空行 + Off: 行。Apply = ウィンドウのボタン名。Default 行 = kSetOn。 |
| kSetInventoryOnly | Immersion: チェックボックスのラベル | Dress yourself from inventory only | 自分は所持品だけで着替える | [Player] AddMissingPieces の反転（チェック = 0）。既定オン。INI コメントがこのラベルを引用。 |
| kSetInventoryOnlyTip | ↑ のツールチップ | Dressing yourself uses only items you carry.⏎ NPCs always get what they need, but you can't take those items from them.⏎ ⏎ Off: missing items are created in your inventory for free, which can break game balance.⏎ Keeping this on is strongly recommended. | 自分を着替えさせるときは、持っているアイテムだけを使います。⏎ NPC には必要なものが渡りますが、それを NPC から取り上げることはできません。⏎ ⏎ オフ: 足りないアイテムが無料で所持品に作られ、ゲームバランスを崩すことがあります。⏎ オンのままにすることを強くおすすめします。 | 2 文 + 空行 + Off: 2 文。Default 行 = kSetOn。 |
| kSetCorpseLoot | Immersion: ドロップダウンのラベル | Corpse loot | 死体の所持品 | [General] CorpseLoot。既定 Livery。 |
| kSetCorpseLootBoth | ↑ の選択肢 | Both outfits | 両方の衣装 | INI 値 Both。 |
| kSetCorpseLootLivery | ↑ の選択肢（既定） | Livery outfit only | Livery の衣装のみ | INI 値 Livery。 |
| kSetCorpseLootOriginal | ↑ の選択肢 | Original outfit only | 元の衣装のみ | INI 値 Original。 |
| kSetCorpseLootTip | ↑ のツールチップ | Which outfit stays on the corpse of an NPC dressed by Livery.⏎ Items you gave them yourself always stay.⏎ ⏎ {0}: removes what they wore before, so a corpse never holds two outfits.⏎ A unique NPC's items, enchanted items, quest items and a few exceptions, such as the Execution Hood, always stay.⏎ Add your own exceptions in Data/SKSE/Plugins/Livery/CorpseLoot.⏎ ⏎ {1}: Livery takes back its items and restores their original outfit. | Livery が着せ替えた NPC の死体に、どの衣装を残すかを選びます。⏎ 自分で渡したアイテムは常に残ります。⏎ ⏎ {0}: 元の装備を取り除き、死体に衣装が二重に入るのを防ぎます。⏎ ユニーク NPC の装備、付呪品、クエストアイテム、死刑囚のフードなど一部の例外は残ります。⏎ 例外は Data/SKSE/Plugins/Livery/CorpseLoot に追加できます。⏎ ⏎ {1}: Livery のアイテムを回収し、NPC を元の衣装に戻します。 | {0} = Livery outfit only、{1} = Original outfit only。Default 行は設定ページが付ける。日本語名はゲームの「死刑囚のフード」。 |

### Window

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSetLivePreviewOnOpen | Window: チェックボックスのラベル | Live Preview on open | 開いたときにライブプレビュー | [General] LivePreview。既定オン。Live Preview の表記一致。 |
| kSetLivePreviewOnOpenTip | ↑ のツールチップ | Starts with Live Preview enabled each time you open Livery. | Livery を開くたびに、ライブプレビューをオンにして始めます。 | 一文。Default 行 = kSetOn。 |
| kSetCameraSpeed | Window: スライダーの前のラベル | Preview camera speed | プレビューカメラの速さ | [Camera] SpeedPercent。10〜200%、表示は「100%」。 |
| kSetCameraSpeedTip | ↑ のツールチップ | Adjusts camera movement speed.⏎ Use WASD, mouse drag, and scroll wheel to control the camera. | カメラの移動の速さを変えます。⏎ カメラは WASD、マウスのドラッグ、ホイールで操作します。 | 2 文。Default 行なし（唯一の例外のひとつ）。WASD は英字のまま。 |
| kSetListInventory | Window: チェックボックスのラベル | List your inventory for NPCs | NPC の画面に所持品を表示 | [Window] ShowPlayerInventory。既定オン。オフだと下 2 つがグレー。 |
| kSetListInventoryTip | ↑ のツールチップ | In an NPC's window, also lists your armor under \"<your name>'s Inventory\". | NPC のウィンドウに、あなたの防具も「<あなたの名前>の所持品」として表示します。 | 一文。「<your name>'s Inventory」は NPC ウィンドウ内の見出し（kGroupPlayerInventory「{0}'s Inventory」）と一致させる。Default 行 = kSetOn。 |
| kSetExcludeEquipped | Window: 字下げチェックボックスのラベル | Exclude equipped items | 装備中のアイテムを除く | [Window] ShowPlayerWornPieces の反転（チェック = 0）。既定オン。INI コメントがこのラベルを引用。 |
| kSetExcludeEquippedTip | ↑ のツールチップ | Leaves out items you're wearing unless you carry another copy. | 別の複製を持っていない限り、着ているアイテムは表示しません。 | 一文。Default 行 = kSetOn。 |
| kSetExcludeFavorites | Window: 字下げチェックボックスのラベル | Exclude favorites | お気に入りを除く | [Transfer] ProtectFavorites。既定オン。 |
| kSetExcludeFavoritesTip | ↑ のツールチップ | Excludes items marked as favorites.⏎ Quest items are always excluded. | お気に入りにしたアイテムを除きます。⏎ クエストアイテムは常に除きます。 | 2 文。Default 行 = kSetOn。 |
| kSetShowSlotColumn | Window: チェックボックスのラベル | Show Slot column | 部位の列を表示 | [Window] ShowSlotColumn。既定オフ。Slot = アイテム一覧の列見出し名と一致。 |
| kSetShowSlotColumnTip | ↑ のツールチップ | Shows each item's body slot numbers (e.g., 32, 34). | 各アイテムの部位番号（例: 32, 34）を表示します。 | 一文。Default 行 = kSetOff。 |

### Appearance

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSetWindowSkinTip | Appearance: Window skin ドロップダウンのツールチップ | Takes effect the next time you open the window. | 次にウィンドウを開いたときから反映されます。 | 一文、Default 行なし。ラベル kWindowSkin と選択肢（パレット名）は別セクション。[UI] Palette。 |
| kSetRestorePalette | Appearance: ドロップダウン横のボタン | Restore original palette | パレットを元に戻す | パレット編集時のみ表示。ツールチップは kRestoreOriginalPaletteTooltip（別セクション）。 |
| kSetRestorePaletteTitle | ↑ の確認ポップアップのタイトル | Restore original palette? | パレットを元に戻しますか? | 疑問文。本文は kRestorePaletteQuestion（別セクション）、ボタンは kYes / kNo。 |

### System

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSetRestoreDefaults | System: ボタン | Restore default settings | デフォルト設定に戻す | ツールチップ kSetRestoreDefaultsTip。確認後 RestoreDefaultSettings。 |
| kSetRestoreDefaultsTip | ↑ のツールチップ | Puts every setting on this page back to its default.⏎ Window skin keeps your choice. | このページのすべての設定をデフォルトに戻します。⏎ ウィンドウのスキンはそのままです。 | 2 文。Default 行なし。Window skin = kWindowSkin のラベルと一致。 |
| kSetRestoreDefaultsTitle | ↑ の確認ポップアップのタイトル | Restore default settings? | デフォルト設定に戻しますか? | 疑問文。ボタン kYes / kNo。 |
| kSetRestoreDefaultsQuestion | ↑ の確認ポップアップの本文 | Restore this page's default settings? Window skin stays unchanged. | このページの設定をデフォルトに戻しますか? ウィンドウのスキンは変わりません。 | 2 文。Window skin の表記一致。 |
| kSetReleaseEveryone | System: ボタン（アンインストール手順） | Release everyone | 全員を解放 | INI の [Uninstall] ReleaseEveryone=1 と同じ処理を 1 回だけ行う。 |
| kSetReleaseEveryoneTip | ↑ のツールチップ | Takes Livery's outfits off everyone, player included, and forgets their situational outfits.⏎ Do this before you uninstall Livery. | プレイヤーを含む全員から Livery の衣装を外し、シチュエーションごとの衣装も忘れます。⏎ Livery をアンインストールする前に行ってください。 | 2 文。Default 行なし。 |
| kSetReleaseEveryoneTitle | ↑ の確認ポップアップのタイトル | Release everyone? | 全員を解放しますか? | 疑問文。ボタン kYes / kNo。 |
| kSetReleaseEveryoneQuestion | ↑ の確認ポップアップの本文 | Release all characters dressed by Livery? Do this before uninstalling. | Livery が着替えさせたキャラクター全員を解放しますか? アンインストールの前に行ってください。 | 2 文。 |
