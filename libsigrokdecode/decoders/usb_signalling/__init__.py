##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012 Uwe Hermann <uwe@hermann-uwe.de>
##
## This program is free software; you can redistribute it and/or modify
## it under the terms of the GNU General Public License as published by
## the Free Software Foundation; either version 2 of the License, or
## (at your option) any later version.
##
## This program is distributed in the hope that it will be useful,
## but WITHOUT ANY WARRANTY; without even the implied warranty of
## MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
## GNU General Public License for more details.
##
## You should have received a copy of the GNU General Public License
## along with this program; if not, see <http://www.gnu.org/licenses/>.
##

import os

_TEXTS = {
    'en': {
        'desc': 'USB (low-speed/full-speed) signalling protocol.',
        'longname': 'Universal Serial Bus (LS/FS) signalling',
        'doc': '''
This PD decodes the USB (low-speed and full-speed) signalling protocol.

Electrical/signalling layer (USB spec, chapter 7):

USB signalling consists of two signal lines, both driven at 3.3V
logic levels. The signals are DP (D+) and DM (D-), and normally operate in
differential mode.

Low-speed: The state where DP=1,DM=0 is K, the state DP=0,DM=1 is J.
Full-speed: The state where DP=1,DM=0 is J, the state DP=0,DM=1 is K.

A state SE0 is defined where DP=DM=0. This common mode signal is used to
signal a reset or end of packet (EOP). A state SE1 is defined where DP=DM=1.

Data transmitted on the USB is encoded with NRZI. A transition from J to K
or vice-versa indicates a logic 0, while no transition indicates a logic 1.
If 6 ones are transmitted consecutively, a zero is inserted to force a
transition. This is known as bit stuffing.

Data is transferred at a rate of 1.5Mbit/s (low-speed) / 12Mbit/s (full-speed).

The SE0 transmitted to signal an end-of-packet is two bit intervals long
(low-speed: 1.25uS - 1.50uS, full-speed: 160ns - 175ns).

Details:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'zh_CN': {
        'desc': 'USB（低速／全速）信号层协议。',
        'longname': '通用串行总线（低速与全速）信号层',
        'doc': '''
本协议解码器解码 USB（低速与全速）信号层协议。

电气／信号层（USB 规范第 7 章）：

USB 信号由两根信号线组成，均以 3.3 V 逻辑电平驱动。这两根线是 DP（D+）与 DM（D-），通常工作在差分模式。

低速：DP=1、DM=0 的状态为 K，DP=0、DM=1 的状态为 J。
全速：DP=1、DM=0 的状态为 J，DP=0、DM=1 的状态为 K。

还定义了 DP=DM=0 的状态 SE0，这种共模信号用于表示复位或包结束（EOP）。另定义了 DP=DM=1 的状态 SE1。

USB 上传输的数据采用 NRZI 编码。从 J 到 K 或从 K 到 J 的跳变表示逻辑 0，无跳变表示逻辑 1。如果连续发送 6 个 1，则插入一个 0 以强制产生跳变，这称为位填充。

数据传输速率为 1.5 Mbit/s（低速）／12 Mbit/s（全速）。

用于表示包结束的 SE0 持续两个位时间（低速：1.25 µs 至 1.50 µs，全速：160 ns 至 175 ns）。

详情：
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'de_DE': {
        'desc': 'USB-Signalisierungsprotokoll (Low Speed/Full Speed).',
        'longname': 'Universal Serial Bus (LS/FS), Signalisierung',
        'doc': '''
Dieser Protokoll-Decoder dekodiert das USB-Signalisierungsprotokoll (Low Speed und Full Speed).

Elektrische Schicht und Signalisierung (USB-Spezifikation, Kapitel 7):

Die USB-Signalisierung besteht aus zwei Signalleitungen, die beide mit 3,3-V-Logikpegeln angesteuert werden. Es sind DP (D+) und DM (D-), die normalerweise im Differenzbetrieb arbeiten.

Low Speed: Der Zustand DP=1, DM=0 ist K, der Zustand DP=0, DM=1 ist J.
Full Speed: Der Zustand DP=1, DM=0 ist J, der Zustand DP=0, DM=1 ist K.

Definiert ist außerdem der Zustand SE0, in dem DP=DM=0 gilt. Dieses Gleichtaktsignal zeigt einen Reset oder das Paketende (EOP) an. Ein weiterer Zustand SE1 ist definiert, wenn DP=DM=1 gilt.

Die auf USB übertragenen Daten sind mit NRZI kodiert. Ein Wechsel von J nach K oder umgekehrt bedeutet logisch 0, kein Wechsel bedeutet logisch 1. Werden sechs Einsen hintereinander übertragen, wird eine Null eingefügt, um einen Wechsel zu erzwingen. Das nennt man Bitstopfen.

Die Datenübertragung erfolgt mit 1,5 Mbit/s (Low Speed) bzw. 12 Mbit/s (Full Speed).

Das zur Anzeige des Paketendes gesendete SE0 dauert zwei Bitintervalle (Low Speed: 1,25 µs bis 1,50 µs, Full Speed: 160 ns bis 175 ns).

Details:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'ru_RU': {
        'desc': 'Протокол сигнального уровня USB (низкая и полная скорость).',
        'longname': 'универсальная последовательная шина (LS/FS), сигнальный уровень',
        'doc': '''
Этот декодер протокола декодирует протокол сигнального уровня USB (низкая и полная скорость).

Электрический уровень и сигнализация (спецификация USB, глава 7):

Сигнализация USB состоит из двух линий, управляемых логическими уровнями 3,3 В. Это линии DP (D+) и DM (D-), обычно работающие в дифференциальном режиме.

Низкая скорость: состояние DP=1, DM=0 — это K, состояние DP=0, DM=1 — это J.
Полная скорость: состояние DP=1, DM=0 — это J, состояние DP=0, DM=1 — это K.

Также определено состояние SE0, в котором DP=DM=0. Этот синфазный сигнал служит для обозначения сброса или конца пакета (EOP). Определено и состояние SE1, когда DP=DM=1.

Данные, передаваемые по USB, кодируются в NRZI. Переход из J в K или наоборот означает логический 0, отсутствие перехода — логическую 1. Если передаётся шесть единиц подряд, вставляется ноль, чтобы вызвать переход. Это называется бит-стаффингом.

Передача данных идёт со скоростью 1,5 Мбит/с (низкая скорость) или 12 Мбит/с (полная скорость).

Передаваемый для обозначения конца пакета SE0 длится два битовых интервала (низкая скорость: 1,25–1,50 мкс, полная скорость: 160–175 нс).

Подробности:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
    'es_MX': {
        'desc': 'Protocolo de señalización USB (baja velocidad y velocidad completa).',
        'longname': 'bus serie universal (LS/FS), señalización',
        'doc': '''
Este decodificador de protocolo decodifica el protocolo de señalización USB (baja velocidad y velocidad completa).

Capa eléctrica y de señalización (especificación USB, capítulo 7):

La señalización USB consta de dos líneas, ambas con niveles lógicos de 3,3 V. Son DP (D+) y DM (D-), y normalmente funcionan en modo diferencial.

Baja velocidad: el estado DP=1, DM=0 es K, y el estado DP=0, DM=1 es J.
Velocidad completa: el estado DP=1, DM=0 es J, y el estado DP=0, DM=1 es K.

También se define el estado SE0, en el que DP=DM=0. Esta señal de modo común sirve para indicar un reinicio o el final de paquete (EOP). Se define además el estado SE1, en el que DP=DM=1.

Los datos transmitidos por USB se codifican en NRZI. Una transición de J a K o viceversa indica un 0 lógico, mientras que la ausencia de transición indica un 1 lógico. Si se transmiten seis unos consecutivos, se inserta un cero para forzar una transición. Esto se conoce como relleno de bits.

Los datos se transfieren a 1,5 Mbit/s (baja velocidad) o 12 Mbit/s (velocidad completa).

El SE0 que se transmite para indicar el final de paquete dura dos intervalos de bit (baja velocidad: 1,25 µs a 1,50 µs; velocidad completa: 160 ns a 175 ns).

Detalles:
https://en.wikipedia.org/wiki/USB
http://www.usb.org/developers/docs/
''',
    },
}

from .pd import Decoder


def set_language(language=None):
    """Pick the texts for a language tag such as "zh_CN".

    Any number of languages can be in _TEXTS; a tag that is not there falls
    back to its base language and then to English, so a decoder translated
    into some languages only is never left blank.
    """
    tag = (language or 'en').replace('-', '_')

    texts = _TEXTS.get(tag)
    if texts is None:
        base = tag.split('_')[0]
        texts = next((v for k, v in _TEXTS.items()
                      if k.split('_')[0] == base), None)
    texts = texts or _TEXTS['en']

    globals()['__doc__'] = texts['doc']
    Decoder.desc = texts['desc']
    Decoder.longname = texts.get('longname') or _TEXTS['en']['longname']


set_language(os.environ.get('U3_UI_LANG'))
