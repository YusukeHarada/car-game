# car-game（仮題: Coastline Drift）

ドリフトとニトロが主役の、アーケード風レーシングゲームです。Unreal Engine 5.8向けのC++プロジェクトで、1コース・3周・12台のレースを遊べます。

車3種類と海沿いのコースの素材が入っています。UEで最初に開いたときに自動で組み込まれるので、素材を探したり買ったりする必要はありません。出典は [Assets/CREDITS.md](Assets/CREDITS.md) にあります。

## 操作

| 操作 | キーボード | ゲームパッド |
|---|---|---|
| スタート | Enter | Start / 下ボタン |
| アクセル / ブレーキ | W / S、↑ / ↓ | 右トリガー / 左トリガー |
| ハンドル | A / D、← / → | 左スティック、十字キー |
| ニトロ | Space | 下ボタン |
| 視点の切り替え | C | 上ボタン |
| 最初からやり直す | R | Select |

**ドリフトのやり方**: 時速90km以上でハンドルを切りながら、アクセルを一瞬離します（ブレーキを軽く踏んでも入ります）。滑り始めたらアクセルを踏み直し、切り込んで角度を保ちます。逆ハンドルで元に戻ります。滑っている間にニトロが溜まり、1本以上あれば使えます。

## MacBook Airでの準備

> MacBook Air（Apple Silicon、メモリ16GB）、macOS 27.0.1、Xcode 27.0、UE 5.8.4の組み合わせで、エディタ用のビルド、素材の取り込み、エディタでのプレイまで動くことを確かめました（2026年12月）。Epicの[公式の対応表](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine?application_version=5.8)には、macOS 27とXcode 27はまだ載っていません。アプリとしての書き出しは試していません。

1. Epic Games Launcherを入れてサインインし、Unreal Engine **5.8.4** のインストール画面を開きます。オプションではStarter Content、Templates、Engine Source、デバッグ用シンボル、Mac以外の対象機種を外します。表示される必要な容量に、Xcodeと作業用の余裕を足して、空き容量に収まるか確かめます。
2. App StoreからXcodeを入れて一度起動し、規約に同意します。追加の部品はmacOS用だけで足ります。iOSなどのシミュレーターは要りません。続けて、Xcodeの設定（Settings）の「Components」から**Metal Toolchain**を入れます。描画に必要な部品で、Xcode本体には入っていません。
3. 空き容量をもう一度確かめて、UE 5.8.4を入れます。別の版を使う場合は、`CarGame.uproject` をテキストエディタで開き、`"EngineAssociation": "5.8"` をその版に書き換えます。
4. `CarGame.uproject` を開きます。モジュールを再ビルドするか聞かれたら「Yes」を選びます。
5. 初回だけ「車と景色を準備しています」と出ます。「準備ができました」と表示されるまで待ちます。
6. 再生ボタン（Play）を押し、ゲーム画面を一度クリックしてからEnterを押します。

質感の計算（シェーダーのコンパイル）が終わるまでは、画面の一部が灰色や黒に見えることがあります。

車が箱のままのときや、準備に失敗したと出たときは、エディタのOutput Logの入力欄を「Python」に切り替え、`import carassets; carassets.prepare()` と入力してください。

ビルドに失敗したときは、Finderで `CarGame.uproject` を右クリックしてXcodeプロジェクトを生成し、Xcodeでビルドすると詳しいエラーを見られます。ログも手がかりになります。Macでは、ログはプロジェクトの `Saved/Logs/` ではなく、次の場所に書かれます。

- エディタのログ: `~/Library/Logs/Unreal Engine/CarGameEditor/CarGame.log`
- ビルドのログ: `~/Library/Logs/Unreal Engine/LocalBuildLogs/`

## トレイラーを撮る

実際のゲーム画面から、約30秒の動画（1920×1080、音つき）を作ります。運転もカメラも自動です。[ffmpeg](https://ffmpeg.org/)（`brew install ffmpeg`）と、15GB以上の空き容量が要ります。

1. `Tools/Trailer/make_trailer.sh preview` で、場面ごとに1枚ずつ試し撮りします。`Saved/Trailer/preview.jpg` に一覧ができます。
2. `Tools/Trailer/make_trailer.sh` で本番を撮ります。`Saved/Trailer/coastline-drift-trailer.mp4` が完成品です。

撮影中はゲームの窓を隠さないでください。1コマずつ止めて撮るので画面の動きは遅く見えますが、完成した動画は普通の速さになります。場面とカメラは `Source/CarGame/RaceCore/TrailerDirector.cpp` の表で変えられます。曲と効果音はこのゲーム用に作ったものです。

## 知り合いに渡す（Mac）

UEを入れなくても遊べるアプリを作り、ZIPにまとめます。遊べるのはApple Silicon（M1以降）のMacだけです。15GB以上の空き容量が要ります。

1. `Tools/Release/make_mac_app.sh` を実行します。
2. `Saved/Release/Coastline Drift/` のアプリを起動し、自分のMacで遊べることを確かめます。
3. `Saved/Release/CoastlineDrift-Mac.zip` を、Dropboxなどで送ります。

Appleの確認（公証）を受けていないので、受け取った人のMacでは最初に警告が出ます。開き方は、ZIPに入る [はじめにお読みください.txt](Tools/Release/はじめにお読みください.txt) に書いてあります。`Content/ThirdParty/` に入れた市販アセットを使っている場合は、アプリに含めて配ってよいか、先に規約を確かめてください。

## ブラウザ版を作る（MacでもWindowsでも遊べる）

UEを使わずに、同じレースをブラウザで動かす版です。車の動き、ライバル、コース、エンジン音の計算は `RaceCore` をそのまま変換して使い、画面だけを `Web/src/` で描きます。UE版より光や影の質は落ちます。

- `Web/build.sh`: `build/web/index.html` を作ります。この1ファイルだけで遊べます。[Emscripten](https://emscripten.org/) とNode.jsが要ります。
- `Web/test/check.sh`: 元のC++と同じレースになるか、開いて遊べるかを検査します。
- `Web/record.cjs`: 公開用READMEに載せるGIF（`Web/play.gif`）を撮り直します。
- `Web/publish.sh 出力先`: 公開用リポジトリに入れる一式を書き出します。直すときは、公開用ではなくこちらを直してください。

## 手持ちのコースを使う

1. アセットを `Content/ThirdParty/` に入れます。このフォルダーはGitの対象外です。市販アセットは再配布できないことが多いので、公開リポジトリには含めないでください。
2. コースのマップを開き、**RaceCourse** をアクター配置パネルで検索して置きます。
3. スプラインの点を、道路の中央に沿って1周分並べます。点を選んでAltキーを押しながら動かすと、点を増やせます。**最初の点がスタートライン**で、点の順番が走る向きです。
4. RaceCourseの `Half Width` に、走れる幅の半分をメートルで入れます。場所によって幅が違うときは、その点のScale Yを変えます（1.0が標準）。
5. World SettingsのGameMode Overrideは「None」にします。ほかのGameModeが入っていると、このゲームが始まりません。
6. Playを押します。

| RaceCourseの項目 | 内容 |
|---|---|
| Start Offset | スタート位置をずらす距離（m） |
| Reverse Direction | 逆回りにする |
| Laps | 周回数 |
| Player Car / Rival Cars | 使う車（次の節で作るもの） |

- スプラインの高さは大まかでかまいません。路面より上に10m、下に2m以内のずれなら、実際の路面に合わせて走ります。
- 画面下に「No road collision found」と出たら、道路メッシュにコリジョンがないか、スプラインが路面から離れています。
- スタート地点の後ろに、12台が並ぶ110mほどの道が必要です。
- 壁は道幅の設定で決まります。マップ側のガードレールより少し内側に合わせてください。

## 手持ちの車を使う

1. コンテンツブラウザで右クリックし、Miscellaneous → Data Asset → **CarVisualData** を作ります。
2. `Body Mesh` と `Wheel Mesh` を設定します。
3. `Body Transform` で、車体の正面が+X、原点が車体中央の地面になるように合わせます。
4. `Wheel Transform` で、車軸がY方向になるように合わせます。
5. `Wheel Positions` に4輪の中心（cm、左前・右前・左後・右後の順）、`Wheel Radius` に半径を入れます。
6. RaceCourseの `Player Car` と `Rival Cars` に設定します。

車体の色を変えられるマテリアルなら、そのパラメーター名を `Tint Parameter` に入れると、車ごとに色が変わります。

## 重いとき

設定は `Config/DefaultEngine.ini` にあります。MacBook Air向けに、Lumen、Nanite、Virtual Shadow Mapsを切り、描画解像度70%、上限60fpsにしてあります。

- `r.ScreenPercentage` を60や50に下げる
- `r.AntiAliasingMethod` を4（TSR）から2（TAA）に変える
- `t.MaxFPS` を30にする（発熱対策にもなります）
- ゲーム画面のウィンドウを小さくする

速度は、ゲーム中に`` ` ``キーでコンソールを開き、`stat fps` や `stat unit` で確認できます。

Naniteを前提に作られたコースは、Naniteを切ると粗い代替メッシュで表示されたり、重くなったりします。軽めのアセットをおすすめします。

## 手触りの調整

加速、最高速、ドリフトの曲がりやすさや角度、ニトロの溜まり方は、`Source/CarGame/RaceCore/CarSim.h` の `CarSpec` にまとまっています。ライバルの速さは `RaceSim.cpp` の `Reset` にあります。

## 構成とテスト

- `Source/CarGame/RaceCore/`: 挙動、AI、レース規則、内蔵コースの形と景色の配置。UEに依存しない標準C++
- `Source/CarGame/`: 入力、カメラ、表示、HUD、音
- `Assets/`: 車と景色の元データ
- `Content/Python/`: 元データをUE用に変換するスクリプト。結果は `Content/Generated/`（Gitの対象外）に入ります
- `Tests/`: RaceCoreのテスト。UEなしで動きます（CMakeが必要）

```sh
cmake -S Tests -B build && cmake --build build && ctest --test-dir build --output-on-failure
```

`.uasset` と `.umap` はGit LFSで管理します。自作のマップなどをコミットする前に、`git lfs install` を実行してください。
