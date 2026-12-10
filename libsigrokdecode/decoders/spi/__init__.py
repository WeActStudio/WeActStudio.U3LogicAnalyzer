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
        'desc': 'Full-duplex, synchronous, serial bus.',
        'longname': 'Serial Peripheral Interface',
        'doc': '''
The SPI (Serial Peripheral Interface) protocol decoder supports synchronous
SPI(-like) protocols with a clock line, a MISO and MOSI line for data
transfer in two directions, and an optional CS# pin.

Either MISO or MOSI (but not both) can be optional.

If CS# is supplied, data is only decoded when CS# is asserted (clock
transitions where CS# is not asserted are ignored). If CS# is not supplied,
data is decoded on every clock transition (depending on SPI mode).
''',
    },
    'zh_CN': {
        'desc': '全双工、同步、串行总线。',
        'longname': '串行外设接口',
        'doc': '''
SPI（串行外设接口）协议解码器支持同步的 SPI（及类似）协议，带时钟线、用于双向数据传输的 MISO 与 MOSI 线，以及可选的 CS# 引脚。

MISO 与 MOSI 可以只接其中一根（不能两根都不接）。

如果接了 CS#，则只在 CS# 有效期间解码数据（CS# 未有效时的时钟跳变会被忽略）。如果没接 CS#，则在每次时钟跳变时解码数据（取决于 SPI 模式）。
''',
    },
    'de_DE': {
        'desc': 'Vollduplex-Synchron-Serienbus.',
        'longname': 'Serial Peripheral Interface',
        'doc': '''
Der Protokoll-Decoder für SPI (Serial Peripheral Interface) unterstützt synchrone SPI(-ähnliche) Protokolle mit Taktleitung, MISO- und MOSI-Leitung für die Datenübertragung in beide Richtungen sowie optionalem CS#-Pin.

MISO oder MOSI (aber nicht beide) können optional sein.

Ist CS# angeschlossen, werden Daten nur dekodiert, solange CS# aktiv ist (Taktflanken bei inaktivem CS# werden ignoriert). Ohne CS# werden Daten bei jeder Taktflanke dekodiert (je nach SPI-Modus).
''',
    },
    'ru_RU': {
        'desc': 'Полнодуплексная синхронная последовательная шина.',
        'longname': 'последовательный периферийный интерфейс',
        'doc': '''
Декодер протокола SPI (Serial Peripheral Interface) поддерживает синхронные SPI(-подобные) протоколы с линией тактового сигнала, линиями MISO и MOSI для передачи данных в двух направлениях и необязательным выводом CS#.

MISO или MOSI (но не обе линии) могут быть необязательными.

Если CS# подключён, данные декодируются только при активном CS# (тактовые фронты при неактивном CS# игнорируются). Если CS# не подключён, данные декодируются на каждом тактовом фронте (в зависимости от режима SPI).
''',
    },
    'es_MX': {
        'desc': 'Bus serie síncrono y dúplex completo.',
        'longname': 'interfaz periférico serie',
        'doc': '''
El decodificador del protocolo SPI (Serial Peripheral Interface) admite protocolos SPI (y similares) síncronos con línea de reloj, líneas MISO y MOSI para la transferencia de datos en ambos sentidos y un pin CS# opcional.

MISO o MOSI (pero no ambas) pueden ser opcionales.

Si se conecta CS#, los datos solo se decodifican mientras CS# está activo (las transiciones de reloj con CS# inactivo se ignoran). Si no se conecta CS#, los datos se decodifican en cada transición de reloj (según el modo SPI).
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
