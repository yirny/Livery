# Livery UI 追加・変更文言一覧（2026-12-18 の英文改修以降）

`src/Strings.h` の f823491（docs/memo-strings-review-1.4.md の基準。2026-12-18 の英文改修を反映）と main（1efd10b、2026-12-27）の比較。新設 22 件（うち未訳 10 件）、英文が変わった文言 7 件（うち 6 件は日本語訳が旧英文のまま）、削除 10 件。未マージの feat/remove-item-dropdown（0d4c3d3）の分は最後の節。
日本語は `Livery_JAPANESE.txt` の現在の訳。訳のないものは「未訳」。
以下は添削・和訳前の比較。添削・和訳の結果は `src/Strings.h` と `Livery_JAPANESE.txt` に反映済み（kOutfitsUnchanged と kGroupOutfitsUnchanged は、単複共通の文になった kOutfitUnchanged・kGroupOutfitUnchanged にまとめて削除）。未マージの節だけは採用した文言を載せ、main へのマージ時に反映する。
形式は docs/memo-strings-review-1.4.md と同じ。場面: その文言を表示する部品。「↑の」は直前の行を指す。⏎ は改行（`\n`）。

## 新設（22 件）

### Save ページの確認ポップアップ（4 件）

Create New Outfit または Update Existing Outfit タブで Wear Now（グループでは Apply Now）をオンにして保存するとき、確認が要る場合に出るポップアップ。その中のチェックをオフにしたとき、置き換えの質問の代わりに出る。確定ボタンは Create / Save に変わり、着替えずに保存だけする。

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOutfitUnchanged | 対象が個人 | {0}'s {1} outfit will remain unchanged. | 未訳 | {0} = 対象の名前、{1} = シチュエーション名（Default も）。全文。例: Lydia's Town outfit will remain unchanged. |
| kOutfitsUnchanged | ↑同（その行の Random Outfit がオン） | {0}'s {1} outfits will remain unchanged. | 未訳 | 複数形 |
| kGroupOutfitUnchanged | 対象がグループ | The {0} outfit for {1} will remain unchanged. | 未訳 | {0} = シチュエーション名、{1} = グループ名。個人用と値の順が逆。例: The Town outfit for Bandits will remain unchanged. |
| kGroupOutfitsUnchanged | ↑同（Random Outfit がオン） | The {0} outfits for {1} will remain unchanged. | 未訳 | 複数形 |

### Dress ページと保管品（3 件）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kSavedWith | Dress ページで読み込んだ衣装の見出しの下、保存時のアイテムを使えない行の警告マークのホバー 1 行目 | This outfit was saved with {0}. | 未訳 | {0} = 保存時のアイテム名。全文。行には実際に着るものが表示される。後ろに使えない理由（Worn by… など）や kCopyInstead「A copy will be worn instead.」が続くことがある |
| kStoredItemWorn | Dress・Edit ページで、個々のアイテム行と並ぶ防具自体の行のホバー（チェックすると保管品を着る場合） | A stored item will be worn. | 未訳 | 全文。コピーを着る場合は kCopyInstead「A copy will be worn instead.」（代わりにコピーを着用します。） |
| kTakeItemFrom | NPC が着ている貸し出し中のアイテムを取るときの確認ポップアップ。Dress ページでのチェック、アイテムのドロップダウンでの選択、Manage Stored Items の Take で出る | Take {0} from {1}? | 未訳 | {0} = アイテム名（アイコン付き）、{1} = NPC 名。全文（疑問文）。Manage Stored Items では 1 点につき 1 行。ボタンは Take / Back |

### Situations ページ（4 件）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kOutfitForActor | Situation List の衣装をクリックすると右列に出る詳細の、衣装名の下の行 | {0} outfit for {1} | 未訳 | {0} = シチュエーション名（Default も）、{1} = 対象の名前またはグループ名。断片。例: Town outfit for Lydia |
| kBackToOutfitList | ↑の詳細の一番下のボタン | Back to Outfit List | 未訳 | ボタン名。右列を衣装一覧に戻す。kOutfitList「Outfit List」の訳は「衣装一覧」 |
| kSituationColor | Edit situation・New situation ポップアップの名前欄左、星アイコンのツールチップ | Icon Color | アイコン色 | クリックで色を選ぶ |
| kRestoreLineColor | Restore Presets ポップアップの変更点の行（Situations・Groups 共通） | {0}: icon color reset | {0}: アイコン色リセット | {0} = プリセット名。他の行の訳は「名前をリセット」「条件をリセット」で、「を」の有無が不揃い |

### Groups ページ（1 件）

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kGroupColor | グループ編集欄・New group ポップアップの名前欄左、人型アイコンのツールチップ | Icon Color | アイコン色 | kSituationColor と同文 |

### 色の名前（10 件）

場面はすべて、アイコンの色を選ぶポップアップの色見本のツールチップ。

| ID | English | 日本語 | 備考 |
|---|---|---|---|
| kColorSnowberryRedDark | Snowberry red - Dark | スノーベリーレッド（暗） | |
| kColorSheogorathPinkDark | Sheogorath pink - Dark | シェオゴラスピンク（暗） | |
| kColorDeathbellPurpleDark | Deathbell purple - Dark | デスベルパープル（暗） | |
| kColorJazbayBlueDark | Jazbay blue - Dark | ジャズベイブルー（暗） | |
| kColorColdharbourCyanDark | Coldharbour cyan - Dark | コールドハーバーシアン（暗） | |
| kColorGlassTealDark | Glass teal - Dark | グラスティール（暗） | |
| kColorSprigganGreenDark | Spriggan green - Dark | スプリガングリーン（暗） | |
| kColorLunaYellowDark | Luna yellow - Dark | ルナイエロー（暗） | |
| kColorDwarvenGoldDark | Dwarven gold - Dark | ドワーフゴールド（暗） | |
| kColorEbonyBlack | Ebony black | 未訳 | 期間中に追加した Ink black の改名。`Livery_JAPANESE.txt` に旧名の行 `ColorInkBlack`（インクブラック）が残っている |

## 英文が変わった文言（7 件）

| ID | 場面 | 旧 English | 新 English | 日本語（現在の訳） | 訳の状態 |
|---|---|---|---|---|---|
| kCollectionColor | New collection ポップアップ・コレクション編集の名前欄左、色アイコンのツールチップ | Collection Color | Icon Color | アイコン色 | 対応済み |
| kStoredItemsEditHelp | Edit ページの Stored Items 見出しの (?) | Add stored items to this outfit.⏎ They are taken out of the Wardrobe when worn. | They are taken out of the Wardrobe when worn. | この衣装に保管品を追加できます。⏎ 実物は着用時にワードローブから取り出されます。 | 要更新: 削除した 1 文目が残っている |
| kRecentlySaved | Dress ページのアイテム一覧、最近保存した衣装のアイテムを並べる見出し | Recently Saved | Recently Saved to Wardrobe | 最近保存した衣装 | 要更新: 「ワードローブに」がない |
| kSituationListHelp | Situations ページ、Situation List の (?) | Each situation lists the outfits {0} can wear in it.⏎ The lowest applicable situation takes priority. Otherwise, the default outfit is worn. | Each situation lists the outfits {0} can wear in it.⏎ The lowest applicable situation takes priority. Otherwise, the default outfit is worn.⏎ Click an outfit to choose which of its items are worn in that situation. | 各シチュエーションには、そこで{0}が着られる衣装が並びます。⏎ 当てはまるシチュエーションのうち、一番下のものが優先されます。どれも当てはまらなければ、デフォルトの衣装を着ます。 | 要更新: 3 行目が未訳 |
| kOutfitListHelp | Situations ページ、Outfit List の (?) | Drag an outfit onto a situation to add it, or between outfits to set its position.⏎ Drag it to another situation to move it, or back here to remove it.⏎ Click an outfit to preview it, or its arrow to see its items. | Drag an outfit onto a situation to add it.⏎ Drag it to another situation to move it, or back here to remove it.⏎ Click an outfit to preview it. | 衣装をシチュエーションにドラッグすると追加され、衣装の間にドラッグすると位置が決まります。⏎ 別のシチュエーションにドラッグすると移動し、ここに戻すと外れます。⏎ 衣装をクリックするとプレビューされ、矢印をクリックするとアイテムを確認できます。 | 要更新: 削除した「衣装の間」「矢印」の説明が残っている |
| kRestorePresetsHelp | Situations ページ、Restore Presets の (?) | Brings the preset situations back as installed: a removed one returns, empty, and a renamed or edited one gets its name and conditions back.⏎ "Unequip weapons" is turned off.⏎ Situation order and outfit assignments stay the same. | Brings the preset situations back as installed: a removed one returns, empty, and a renamed or edited one gets its name, conditions and icon color back.⏎ "Unequip weapons" is turned off.⏎ Situation order and outfit assignments stay the same. | プリセットのシチュエーションをインストール時の状態に戻します。削除したものは空の状態で戻り、名前や条件を変えたものは元の名前と条件に戻ります。⏎ 「武器を外す」はオフになります。⏎ シチュエーションの並び順と衣装の割り当ては変わりません。 | 要更新: アイコン色に触れていない |
| kRestoreGroupsHelp | Groups ページ、Restore Presets の (?) | Restores the original names and conditions of preset groups.⏎ Removed presets come back with no outfits.⏎ The groups' outfits and order are kept. | Restores the original names, conditions and icon colors of preset groups.⏎ Removed presets come back with no outfits.⏎ The groups' outfits and order are kept. | プリセットグループの名前と条件を初期状態に戻します。⏎ 削除されたグループは衣装の割り当てがない状態で復元されます。⏎ 既存の衣装の割り当てと並び順は維持されます。 | 要更新: アイコン色に触れていない |

## 文言は同じで場面が増えたもの

| ID | English | 日本語 | 増えた場面 |
|---|---|---|---|
| kNameIconLabel | Name / Icon | 名前 / アイコン | Edit situation ポップアップの名前欄のラベル（Default は従来どおり Name） |
| kWearNow / kApplyNow | Wear Now / Apply Now | 今すぐ着用 / すぐに適用 | Save ページの確認ポップアップ内のチェック（新設の最初の節） |
| kFollowersWearCopy | Followers wear copies of unmodified items instead. | フォロワーは、手を加えていないアイテムについてはコピーを着用します。 | 灰色の理由だけでなく、チェックできる保管品の行のホバーにも出る |
| kCopyInstead | A copy will be worn instead. | 代わりにコピーを着用します。 | フォロワー以外の NPC で、手を加えていない保管品の行のホバーにも出る |

## 削除（10 件、訳は不要）

- 保存時の注記: kEquippedStoredLater
- 貸し出し中のアイテムを取る確認（kTakeItemFrom の 1 行にまとまった）: kTakeWornQuestion、kTakeWornCopy、kTakeWornNoCopy、kTakeLentQuestion、kTakeLentWhen、kWearAnotherItem、kWearACopy、kChoosingTakesIt
- Situations ページ: kSituationsLabel

## 未マージ: feat/remove-item-dropdown

main に取り込むと加わる文言（2 件）。

| ID | 場面 | English | 日本語 | 備考 |
|---|---|---|---|---|
| kNotSavedInOutfit | Dress ページで、着ている衣装に保存されていない、プレイヤーが付呪したアイテムにチェックした行の警告マークのホバー 1 行目 | Not saved in this outfit. | この衣装には登録されていません。 | 全文。重ね着用衣装のアイテムではこの行だけ |
| kUpdateToKeep | ↑の 2 行目 | Press Update to save it in this outfit. | この衣装に登録するには「更新」を押してください。 | 全文。ブランチの現在の英文は Press Update to keep wearing it. で、差し替えが要る。Update は Dress ページのボタン名（kUpdate、訳: 更新）。押さないと次の着替えで外れる |

アイテムのドロップダウンの廃止に伴い削除される文言（5 件）: kUseOutfitDefault、kWearsUnenchanted、kAvailableToStore、kNoUnenchantedAvailable、kStoreWhichItem。kTakeItemFrom の場面からもドロップダウンが外れる。
