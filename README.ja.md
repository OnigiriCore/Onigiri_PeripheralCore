<img align="right" src="docs/icon.svg" width="104" alt="Onigiri_PeripheralCore">

# Onigiri PeripheralCore

PIC18、dsPIC33、PIC32CMの6型番で共通のC11 APIを使うためのライブラリです。クロックやピン設定は型番ごとに分け、通信のタイムアウト、エラー処理、CSの扱いを共通化しています。

[English](README.md) · [対象デバイス](SUPPORT_MATRIX.md) · [移行ツールの日本語ガイド](docs/MIGRATION_ACCELERATOR.ja.md)

[Pinbus 実験集](examples/pinbus/README.ja.md) では、位置指令の可逆圧縮、8入力ADCの位相補正、16並列UARTを基板なしで試せます。

## ボードなしで試す

Python 3.10以降とC11コンパイラを用意し、リポジトリ直下で次のコマンドを実行します。Windowsでは環境に合わせて `python` に読み替えてください。

```sh
python3 tools/mcu.py smoke
python3 tools/migration_accelerator.py self-test
python3 examples/migration/stm32-representative/run_trials.py --check
```

順番に、共通APIとレジスタ模擬試験、移行判定ツールの自己試験、STM32の4例に対する判定の再現性を確認できます。終了コードが0以外なら、失敗した試験の出力を確認してください。

## 実装の読み方

- [共通ヘッダ](include/mcu_hal/) と [APIの取り決め](docs/contracts/HAL_CONTRACT.md) で引数とエラー時の挙動を確認します。
- [型番別の実装](targets/) と [ボード定義](boards/profiles/) で対象品とピン配置を照合します。
- 既存のSTM32コードを使う場合は [移行例](examples/migration/actual/) で割り込み、DMA、クロック設定の変更点を確認します。

開発プレビューです。実機試験は未実施です。移行判定だけで対象デバイスの動作やタイミングを保証することはできません。

[検証手順](docs/DEVELOPMENT.md) · [ライセンス](LICENSE) · [第三者の著作物](docs/THIRD_PARTY.md)
