# Onigiri PeripheralCore Migration Accelerator

[English（正本）](MIGRATION_ACCELERATOR.md)

STM32 HAL／CMSIS-DriverのソースからOnigiri PeripheralCoreへの移行を、技術面で
評価するオフラインツールです。Python標準ライブラリのみで動き、ソースの
アップロードや書き換えは行いません。公開版ツールは0.1.0、評価schemaは1.2です。

## 実行環境と基本操作

Python 3.10以降を用い、Linux／Windowsのリポジトリルートで実行します。
Windowsで実行名が`python`の場合は、以下の`python3`を置き換えてください。
評価だけならVendorコンパイラや追加Pythonパッケージは不要です。

```bash
python3 tools/migration_accelerator.py customer-report PATH_TO_PROJECT --out migration-report
```

JSON、単独HTML、Markdown、SHA-256一覧付きZIPを生成します。既存の
`customer-report`というコマンド名は、共有用に情報を絞った技術レポートを
意味します。ソース本文とファイルパスを含めず、プロジェクト名をfingerprint
由来の表示へ置き換えます。デバイス情報、API名、技術要件、fingerprintは残るため、
共有前に内容を確認してください。任意の識別文字列すべてを匿名化する機能ではありません。

詳細な技術レポートと検証計画は次のように作成します。

```bash
python3 tools/migration_accelerator.py assess PATH_TO_PROJECT --include-paths --output assessment.json
python3 tools/migration_accelerator.py report assessment.json --audience technical --out technical-report
python3 tools/migration_accelerator.py poc-plan assessment.json --output poc-plan.json
python3 tools/migration_accelerator.py nativeize assessment.json --output nativeization-plan.json
```

`--include-paths`を指定した詳細評価には相対ソースパスが入ります。同じ評価から
共有用レポートを作る場合はパス情報を再度除去します。`--audience all`は両方を出力します。
従来の`fae`は同じ詳細技術情報を`fae-technical`ファイル名で出す互換aliasとして残します。
公開機能は移行分類、静的なMCU適合度、工数帯、PoC／HIL計画、証拠のZIP化、
ローカル技術feedbackです。

## 結果の読み方

| 分類 | 意味 |
|---|---|
| `AUTO` | 検出した呼び出しが現行のblocking互換範囲に入る |
| `AUTO_WITH_SERVICE` | portable serviceの組み込みとcallback動作の確認が必要 |
| `NEEDS_DMA_BACKEND` | 実際のtarget DMA executorの実装と検証が必要 |
| `NEEDS_ADAPTATION` | target固有の意味や統合作業が残る |
| `BLOCKED` | 現行profileに対応する実装がない |
| `INSUFFICIENT_EVIDENCE` | 未走査や証拠不足のため肯定的に判定できない |

これは字句走査であり、Cコンパイラによる意味解析ではありません。API名の認識率は
アプリ全体の移行成功率を意味しません。clock／MSP／IRQ／DMA／watchdog方針、
calibration／filter、advanced timerなどの差は別に確認します。

6機種の順位は静的な候補一覧です。性能・メモリ・遅延・電気特性・安全性・
セキュリティ・価格・供給・量産可否は評価しません。既存の状態名
`NOT_ASSESSED_REQUIRES_FAE`と`board_hil=NOT_RUN`は、その別検証が未完了という
意味です。HostテストやVendorコンパイルの成功でHILをPASSにはしません。

## 証拠とfeedback

```bash
python3 tools/migration_accelerator.py evidence-pack assessment.json --report-dir technical-report --hil-state NOT_RUN --output migration-evidence.zip
python3 tools/migration_accelerator.py feedback-add --database migration-outcomes.json --record migration/examples/anonymized-outcome.json
python3 tools/migration_accelerator.py feedback-summary --database migration-outcomes.json
```

`--hil-state PASS`には明示的な`--hil-evidence FILE`が必要です。ツールは証拠と
ハッシュをまとめますが、測定品質を自動承認しません。証拠ZIPは詳細レポートも
含められるため、共有用の匿名化ZIPとは扱いが異なります。feedbackは宣言された
技術項目だけを受け付け、ローカルに保存します。値にも識別情報を入れないでください。
feedbackからルールを自動変更する処理はありません。

## 再現確認

```bash
python3 tools/migration_accelerator.py self-test
python3 -m unittest discover -s tests/migration_accelerator -v
python3 -m unittest discover -s tests/release -p test_assessment_release.py -v
python3 examples/migration/stm32-representative/run_trials.py --check
python3 examples/migration/actual/validate_migrations.py
```

代表例は時刻を固定して生成結果とSHA-256を比較します。意図した変更の再生成は
`run_trials.py --write`で行い、差分を確認します。F446→MC、L476→MC、G474→CKの
移行例も同梱します。現在のVendorビルド証拠がなければvalidatorはNOT_RUNと報告します。
exact-deviceのコンパイル後に`validate_migrations.py --require-build`を実行すると、
ELF／HEXとソースの一致まで必須になります。実機書き込みは行いません。
