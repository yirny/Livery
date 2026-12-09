# Livery — 衣装の Category 機能：検討の経緯

2026-12-09 / 第三者への共有用

## 1. 背景

Livery - Outfit Manager は Skyrim SE/AE 向けの衣装管理 MOD。プレイヤーや NPC が着ている装備を「衣装（outfit）」として Wardrobe（全セーブ共通のライブラリ）に保存し、NPC やプレイヤーに割り当てる。

衣装の一覧（以下「衣装リスト」）はウィンドウ内の4か所に出る：Wardrobe ページ、Situations ページ、Load ページ、Save ページの Update タブ。現在の並べ方は列ラベルのクリックによるソート（Icon / Name、昇順・降順）だけで、選んだソートは設定ファイルに記憶され、4つのリストが共有する。

衣装が増えると、名前の接頭辞やアイコンの色だけでは整理しきれない。そこで、ユーザーが自分で作る分類を衣装に付ける案を検討した。

なお、2026年10月に「Light / Heavy / Clothing」という固定の分類を、使い道がないとして削除している。今回の案はユーザー定義の分類であり、それとは別物である。

## 2. 最初の案（作者のメモ）

- 衣装に Category 属性を持たせる。初期値は「None」。
- すべての衣装リストに Category ごとの小見出しを出す。小見出しは開閉でき、ドラッグ・アンド・ドロップ（D&D）で並び替えられる。小見出しを動かすと、中の衣装も一緒に動く。
- 小見出しをクリックすると右カラムが Category の編集画面になり、アイコンと名前を変えられる。Remove で削除でき、所属していた衣装は None になる。
- Category が None しかないとき、小見出しは出さない。
- Wardrobe の衣装編集画面に Category フィールド（ドロップダウン）を置く。既存の Category と「Add Category...」が並ぶ。
- 「Add Category...」で新しい Category がリストの一番上にでき、選択され、名前欄がアクティブになる。
- Wardrobe の衣装行にグリップを付け、D&D で小見出し間の移動（＝Category の変更）と並び替えができる。仮案として、手動の並びはソート操作で失われる。
- ソートは Category 自体も並び替える（中身は変わらない）。

## 3. 評価で見つかった問題

単一所属のフォルダとして筋は良い、という前提で、次の点が問題になった。

| 問題 | 内容 |
| --- | --- |
| 手動の並びとソートが両立しない | ソートは記憶され、リストは開くたびにそのソートで並ぶ。「ソートで失われる手動順」は事実上いつも失われている。Category をソートで並び替える案も、D&D で決めた小見出しの順を同じ理由で壊す。 |
| クリックの意味が重なる | 小見出しのクリックが「開閉」と「編集画面を開く」の両方になっている。 |
| 名前の衝突 | コード内部に既に `categories` という名前がある（NPC の situation の行を表す印と、現在は隠してあるフィルター用）。 |
| 書き込みの扱いが2通りになる | 既存の衣装の変更は、確認付きの Save だけが書き込む決まりになっている。D&D は即時に書くので、編集画面のフィールド（Save 待ち）と食い違う。 |
| 「Add Category...」の行き先 | 衣装のフィールドから選んだのに、画面が Category 編集に切り替わり、編集中の衣装が消える。その衣装は新しい Category に入らない。 |

## 4. 決まったこと

**名前**

- 画面上は **Category**、コード内部では **Folder** と呼ぶ。

**並び順**

- Category の順は常に手動（D&D）。ソートは Category の中の衣装だけを並べる。
- 衣装も D&D で並び替えられる。整理のための D&D なのに並び替えられないのは期待に反するため。そのために「Custom」というソート状態を持つ。
- Custom への切り替えは、グリップの列のラベルで行う。衣装行のグリップは既に1つの列なので、その上にグリップのアイコンをラベルとして置き、Icon や Name と同じ「押すとその列でソート」にする。新しい列は増えない（§6 の調査を踏まえた結論）。
- Icon や Name でソートしている間の D&D は、Category の移動だけを行う。Custom の順は書き換えないので、いつでも戻れる。
- 検索で絞り込んでいる間も、Custom なら並び替えられる。位置は見えている行を基準に決める：挿入線の下の行の直前、その Category の見えている最後の行より下なら、その行の直後。隠れている行は動かない（§6 の2つ目の調査を踏まえた結論。使ってみて合わなければ「Category の移動だけ」に戻す）。
- Custom の順は Wardrobe のファイルに保存する（全キャラクター共通）。Custom を選んでいる状態は、他のソートと同じく設定ファイルに記憶する。
- Custom の順で、新しい衣装は Category の末尾に入る。Duplicate のコピーは元の衣装の直後に入る。

**None の扱い**

- 値は None のまま、小見出しは「Uncategorized」と表示する。
- Uncategorized はリストの一番下に固定で、ドラッグできない。

**小見出しの操作**

- 行全体のクリックで開閉する。右端の Edit ボタンで編集画面を開く（Situations ページの小見出しと同じ操作）。Edit ボタンは Wardrobe ページだけに出す。
- 開閉の状態はページごとに設定ファイルに記憶する。
- 空の Category も小見出しを出す。ただし検索やフィルターで該当がなくなった Category は隠す。
- 検索中は、該当する衣装を含む Category を、閉じていても一時的に開く。検索を消すと元に戻る。
- 選択中の衣装が閉じた Category にあるとき（作成直後など）は、その Category を自動で開く。
- 畳んだ小見出しに衣装を落とすと、その Category に入る。

**保存の扱い**

- Category は衣装の中身ではなく、整理のための情報として扱う。変更は自動保存する。
- 編集画面の Category フィールドも即時に反映し、「未保存の変更」には数えない。
- 衣装を Duplicate したとき、コピーは同じ Category に入る。

**Category の作成と削除**

- Category を作る入口は、衣装の Category フィールドの「New Category...」だけにする。名前を聞くポップアップを出し、作成してその衣装に割り当て、編集画面に留まる。リスト側に作成ボタンは置かない。
- 新しい Category はリストの一番上に入る。
- 削除は確認ポップアップを出す。衣装は消えず、None になる。

**配置と対象**

- Category フィールドは、編集画面のアイテムリストの上、名前とアイコンの並びに置く。
- D&D（並び替え、Category の移動）は、Situations ページを含む4つのリストすべてで同じように働く。Situations ページでは「situation の行に落とせば割り当て、リスト内に落とせば並び替え」と、落とす先で区別できる。

## 5. 未決定のこと

1. 2段階に分けて作るか（1段階目：属性、小見出し、開閉、フィールド、編集画面。2段階目：D&D と Custom ソート）。
2. 新しい文言（New Category...、Uncategorized、削除のポップアップなど）の確定。
3. コントローラーでの扱い。D&D ができないので、Category の順と Custom の順はマウスだけになる。
4. 着手の時期。別に進行中の機能（Wardrobe に実物のアイテムを保管する機能）と同じリストまわりを触る。

**見送ったこと**

- Wardrobe をキャラクター別にする改修は予定にあるが、今回は一緒にやらない。Category の情報をすべて Wardrobe のファイルに持たせておけば、後でファイルごとキャラクター別に移せる。
- 衣装の複数選択（Shift で範囲、Ctrl で個別。まとめて Category を移す、Remove、Duplicate）は、Category 機能のあとに別途作る。

## 6. 調査：他のアプリは手動の並びとソートをどう両立しているか

| 方式 | 例 | 挙動 |
| --- | --- | --- |
| ソートのメニューに「手動」の項目がある | Spotify（モバイル）の「Custom order」、Todoist の「Manual」 | 手動を選んだときだけドラッグできる。他のソート中はドラッグできない。手動の順は消えない。 |
| 列ラベルを3状態にする | Spotify（デスクトップ） | 列ラベルを押すたびに昇順 → 降順 → ソートなし。矢印が消えた状態が手動順。ソート中はドラッグできない。 |
| 手動順のための列を持つ | Mod Organizer 2 の Priority 列 | Priority 列でソートしているときだけ D&D できる。他の列では「Drag and drop is only supported when sorting by priority」と出る。 |
| ソートは1回きりの並べ直し | Trello のリストの「Sort by」 | ソートするとカードの並びそのものが書き換わり、以前の手動順は残らない。 |
| 手動順がない | Steam のコレクション | 並びはソート項目で決まる。ドラッグで好きな順にしたいという要望が繰り返し出ている。 |

読み取れること：

- 手動順を持つアプリの多くは、手動順を「ソートの選択肢の1つ」として扱い、他のソート中はドラッグを止める。手動順は消さない。
- ソートで手動順を書き換えるのは Trello の方式で、ソートが状態ではなく1回きりの命令になっている場合に限られる。Livery のソートは記憶される状態なので、この方式とは合わない。
- 列ラベルの3状態（Spotify デスクトップ）は列を増やさずに済むが、「並び替えられない」という質問がフォーラムに多く、手動順に戻す方法が気づかれにくい。
- 専用の列（Mod Organizer 2）は分かりやすいが、画面が込み入るので作者は避けたい。

出典：

- [Search, sort and filter in Spotify（Spotify Community）](https://community.spotify.com/forum/en/kb/articles/854-search-sort-and-filter-in-spotify)
- [Spotify is not letting me reorganise my playlist order（Spotify Community）](https://community.spotify.com/t5/Desktop-Windows/Spotify-is-not-letting-me-reorganise-my-playlist-order/m-p/5530456/highlight/true)
- [Sort or group tasks in Todoist（Todoist Help）](https://todoist.com/help/articles/sort-or-group-tasks-in-todoist-WFWD0hrb)
- [Can't sort cards manually（Atlassian Community）](https://community.atlassian.com/forums/Trello-questions/Can-t-sort-cards-manually/qaq-p/1943994)
- [Drag and drop is only supported when sorting by priority（Steam Community、Mod Organizer の話題）](https://steamcommunity.com/app/72850/discussions/0/1456202492183049682)
- [Steam finally lets you take control of your game collection（PC Gamer）](https://www.pcgamer.com/steam-finally-lets-you-take-control-of-your-game-collection-but-needs-more-options)
- [Steam Discussions：コレクション内を好きな順に並べたいという要望](https://steamcommunity.com/discussions/forum/10/3062996006141311529)

### 検索で絞り込んでいる間の並び替え

当初は「検索中のドロップは Category の移動だけ」としていたが、作者から「Mod Organizer 2 は検索中も並び替えでき、ないと困る」という指摘があり、調べ直した。

| アプリ | 絞り込み中の並び替え | 分かったこと |
| --- | --- | --- |
| Mod Organizer 2 | できる（作者の経験） | 資料にある停止条件は「Priority 以外でソート中」だけ。絞り込み中のドロップがどこに入るかを書いた資料は見つからなかった。プラグインが動かないという報告への最初の案内は「フィルター欄を空にして Priority でソート」だった。 |
| Jira（バックログ） | できる | クイックフィルター中のドラッグで、隠れていた課題まで一緒に動いたというバグ報告がある。 |
| Bryntum Grid（UI 部品） | できる | 絞り込み中に見えている2行の間へ落とした行が、間違った位置に入る不具合が報告されている。 |
| Airtable | 条件つき | 自動ソートが有効な間はドラッグで並び替えられない。フィルター中の扱いは確認できなかった。 |

読み取れること：

- 許すアプリと止めるアプリの両方がある。許す側の不具合は、見えている行の番号で数えた位置を、隠れた行も含む全体の順にそのまま当てはめることから起きている。
- ドロップ位置を「見えているこの行の直前」のように行を基準に決めてから全体の順に直せば、この不具合は起きない。
- 検索を消したあと、間に隠れていた行が現れて、思った位置と違って見えることはある。

出典：

- [Unable to reorder plugins on MO2 right hand Plugins tab（ModOrganizer2 Issue #1991）](https://github.com/ModOrganizer2/modorganizer/issues/1991)
- [JSWSERVER-5496（Jira のバグ報告）](https://jira.atlassian.com/browse/JSWSERVER-5496)
- [Reordering inserts at the wrong position when the store is filtered（Bryntum Issue #1764）](https://github.com/bryntum/support/issues/1764)
- [Sorting and record ordering in views（Airtable Support）](https://support.airtable.com/docs/sorting-and-record-ordering-in-views)
- [UI Algorithms: Drag-reordering](https://blog.julik.nl/2022/10/drag-reordering)

## 7. 同じ会話で先に入れた変更

Category とは独立した小さな変更で、実機確認のうえ `main` に入っている（コミット 66a044c）。

- Wardrobe ページの「Edit」リンクを「Edit Items...」に変え、ツールチップ「Add or remove items in this outfit.」を付けた。
- 遷移先の Edit ページから「Layered outfit」と「Keep items beneath」のチェックボックスを外した。どちらも Wardrobe ページ側に残っている。
