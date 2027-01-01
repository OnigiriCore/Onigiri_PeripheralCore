<img align="right" src="docs/icon.svg" width="104" alt="Onigiri_PeripheralCore">

# Onigiri PeripheralCore

[![Public regression](https://github.com/OnigiriCore/Onigiri_PeripheralCore/actions/workflows/regression.yml/badge.svg?branch=main)](https://github.com/OnigiriCore/Onigiri_PeripheralCore/actions/workflows/regression.yml)

**周辺処理は共通のC11 APIで。ピン、クロック、レジスタは型番ごとに。**

[English](README.md) · [対応型番](SUPPORT_MATRIX.md) · [移行ガイド](docs/MIGRATION_ACCELERATOR.ja.md) · [AK Profiler](https://github.com/OnigiriCore/AKProfiler)

例えばI²Cセンサーを別のMCUに移すとき、繰り返しSTARTやタイムアウトの扱いは変えずに済みます。PIC18・dsPIC33・PIC32CMの6型番で、同じ呼び出し方を使えます。

| 入口 | 確認できること |
|---|---|
| [Host試験](tests/host/) | PDOの符号付き16 bit全65,536通りと、Touchの不正な読出し先を拒否した後のデータ保持 |
| [Pinbus実験集](examples/pinbus/README.ja.md) | 位置指令の可逆圧縮、8入力ADCの位相補正、並列UART受信 |
| [PMUの実装例](tests/pmu/probe.c) | dsPIC33AKのサイクル数とストールの測り方 |

## ボードなしで試す

Python 3.10以降とC11コンパイラを用意し、リポジトリ直下で次のコマンドを実行します。Windowsでは環境に合わせて `python` に読み替えてください。

```sh
python3 tools/mcu.py smoke
python3 tools/migration_accelerator.py self-test
python3 examples/migration/stm32-representative/run_trials.py --check
```

順番に、共通APIとレジスタ模擬試験、移行判定ツールの自己試験、STM32の4例に対する判定の再現性を確認できます。終了コードが0以外なら、失敗した試験の出力を確認してください。

## リンク後のコードサイズ

基準版 `c4c1edf4` と同じコンパイラとデバイスパックでビルドし、ELFの実行セクションをバイト単位で集計しました。CKの命令パディングは除いています。

| 型番 | 変更前 (B) | 変更後 (B) | 差分 (B) |
|---|---:|---:|---:|
| dsPIC33AK128MC105 | 30,268 | 30,268 | 0 |
| dsPIC33CK256MP508 | 32,307 | 32,205 | -102 |
| PIC32CM1216MC00048 | 31,454 | 31,330 | -124 |
| PIC32CM2532JH01048 | 26,648 | 26,648 | 0 |
| PIC32CM5112GC00064 | 28,860 | 28,860 | 0 |
| PIC18F56Q35 | 638 | 638 | 0 |

対象型番に合わせてXC8 4.00、XC-DSC 4.00、XC32 6.00のいずれかを用意し、`python3 tools/mcu.py gate KEY` を実行します。表の対象はHAL試験用イメージです。製品全体のFlash使用量や実行時間はアプリの構成に依存します。 [型番別キー](SUPPORT_MATRIX.md)を参照してください。

## 実装の読み方

- [共通ヘッダ](include/mcu_hal/) と [APIの取り決め](docs/contracts/HAL_CONTRACT.md) で引数とエラー時の挙動を確認します。
- [型番別の実装](targets/) と [ボード定義](boards/profiles/) で対象品とピン配置を照合します。
- 既存のSTM32コードを使う場合は [移行例](examples/migration/actual/) で割り込み、DMA、クロック設定の変更点を確認します。

開発プレビューです。実機試験は未実施です。移行判定だけで対象デバイスの動作やタイミングを保証することはできません。

[検証手順](docs/DEVELOPMENT.md) · [ライセンス](LICENSE) · [第三者の著作物](docs/THIRD_PARTY.md)
