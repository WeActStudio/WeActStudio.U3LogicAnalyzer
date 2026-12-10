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

##
## The panel shows the module docstring and the short description of the
## Decoder class as they are, so the language has to be put into place here.
## set_language() is what the frontend calls when the user changes language;
## the module also calls it once with the language the frontend started with.
##

import os

_TEXTS = {
    'en': {
        'desc': 'Asynchronous, serial bus.',
        'longname': 'Universal Asynchronous Receiver/Transmitter',
        'doc': '''
UART (Universal Asynchronous Receiver Transmitter) is a simple serial
communication protocol which allows two devices to talk to each other.

This decoder should work on all "UART-like" async protocols with one
start bit (0), 5-9 databits, an (optional) parity bit, and one or more
stop bits (1), in this order.

It can be run on one signal line (RX or TX) only, or on two lines (RX + TX).

There are various standards for the physical layer specification of the
signals, including RS232, (TTL) UART, RS485, and others. However, the logic
level of the respective pins is only relevant when acquiring the data via
a logic analyzer (you have to select the correct logic analyzer and/or
the correct place where to probe). Once the data is in digital form and
matches the "UART" description above, this protocol decoder can work with
it though, no matter whether the source was on TTL UART levels, or RS232,
or others.
''',
    },
    'zh_CN': {
        'desc': '异步串行总线。',
        'longname': '通用异步收发器',
        'doc': '''
UART（通用异步收发器）是一种简单的串行通信协议，用于两台设备之间的数据通信。

本解码器适用于所有"类 UART"的异步协议：一位起始位（0）、5 至 9 位数据位、
一位可选校验位，以及一位或多位停止位（1），按此顺序排列。

它既可以只接一根信号线（RX 或 TX），也可以同时接两根（RX 与 TX）。

信号的物理层有多种标准，包括 RS232、TTL 电平 UART、RS485 等。不过，引脚
采用的电平标准只在用逻辑分析仪采集数据时才有意义（需要选择正确的逻辑分析仪
与正确的探测位置）。数据一旦以数字形式存在，并且符合上述 UART 帧格式，
本解码器即可处理，无论其来源是 TTL UART 电平、RS232 还是其他标准。
''',
    },
    'de_DE': {
        'desc': 'Asynchroner serieller Bus.',
        'longname': 'Universal Asynchronous Receiver/Transmitter',
        'doc': '''
UART (Universal Asynchronous Receiver Transmitter) ist ein einfaches serielles Kommunikationsprotokoll, mit dem zwei Geräte miteinander kommunizieren können.

Dieser Decoder sollte mit allen "UART-ähnlichen" asynchronen Protokollen arbeiten, die ein Startbit (0), 5 bis 9 Datenbits, ein (optionales) Paritätsbit und ein oder mehrere Stoppbits (1) in dieser Reihenfolge aufweisen.

Er kann auf einer einzigen Signalleitung (RX oder TX) oder auf zwei Leitungen (RX und TX) laufen.

Für die physikalische Schicht der Signale gibt es verschiedene Standards, darunter RS232, (TTL-)UART, RS485 und andere. Die Logikpegel der jeweiligen Pins sind jedoch nur dann relevant, wenn die Daten mit einem Logikanalysator erfasst werden (der richtige Logikanalysator und/oder die richtige Messstelle sind zu wählen). Sobald die Daten in digitaler Form vorliegen und der obigen UART-Beschreibung entsprechen, kann dieser Protokoll-Decoder sie verarbeiten, unabhängig davon, ob die Quelle TTL-UART-Pegel, RS232 oder andere Pegel verwendet.
''',
    },
    'ru_RU': {
        'desc': 'Асинхронная последовательная шина.',
        'longname': 'универсальный асинхронный приёмопередатчик',
        'doc': '''
UART (Universal Asynchronous Receiver Transmitter) — простой последовательный протокол связи, позволяющий двум устройствам обмениваться данными.

Этот декодер должен работать со всеми «UART-подобными» асинхронными протоколами, имеющими один стартовый бит (0), от 5 до 9 битов данных, (необязательный) бит чётности и один или несколько стоповых битов (1) в указанном порядке.

Он может работать по одной линии сигнала (RX или TX) либо по двум линиям (RX и TX).

Для физического уровня сигналов существует несколько стандартов, в том числе RS232, UART с уровнями TTL, RS485 и другие. Однако логические уровни соответствующих выводов важны только при захвате данных логическим анализатором (нужно выбрать правильный логический анализатор и/или правильное место подключения). Если данные уже представлены в цифровой форме и соответствуют приведённому выше описанию UART, этот декодер протокола сможет их обработать — независимо от того, использовались ли уровни TTL UART, RS232 или иные.
''',
    },
    'es_MX': {
        'desc': 'Bus serie asíncrono.',
        'longname': 'receptor/transmisor asíncrono universal',
        'doc': '''
UART (Universal Asynchronous Receiver Transmitter) es un protocolo de comunicación serie sencillo que permite a dos dispositivos comunicarse entre sí.

Este decodificador debería funcionar con todos los protocolos asíncronos «de tipo UART» que tengan un bit de inicio (0), de 5 a 9 bits de datos, un bit de paridad (opcional) y uno o varios bits de parada (1), en ese orden.

Puede ejecutarse sobre una sola línea de señal (RX o TX) o sobre dos líneas (RX y TX).

Existen varios estándares para la capa física de las señales, como RS232, UART con niveles TTL, RS485 y otros. Sin embargo, el nivel lógico de los pines correspondientes solo es relevante cuando los datos se capturan con un analizador lógico (hay que elegir el analizador adecuado o el punto de medida correcto). Una vez que los datos están en forma digital y cumplen la descripción de UART anterior, este decodificador de protocolo puede procesarlos, con independencia de que el origen usara niveles TTL UART, RS232 u otros.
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
