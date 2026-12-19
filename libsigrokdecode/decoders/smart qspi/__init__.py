##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2016 fenugrec <fenugrec users.sourceforge.net>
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

'''
Smart QSPI is a variant of QSPI that detects the width of a transaction
from the traffic itself rather than from the command alone, so that a capture
which mixes Dual SPI and Quad SPI traffic decodes without the mode having to be
set by hand.

The command, address and data phases each run on 1, 2 or 4 lines, and the
decoder follows the line count it sees.
'''

##
## The panel shows the module docstring and the short description of the
## Decoder class as they are, so the language has to be put into place here.
## set_language() is what the frontend calls when the user changes language;
## the module also calls it once with the language the frontend started with.
##

import os

_TEXTS = {
    'en': {
        'desc': 'Full-duplex, synchronous, serial bus, compatible with Dual SPI and Quad SPI interfaces.',
        'longname': 'Smart QSPI',
        'doc': '''Smart QSPI is a variant of QSPI that detects the width of a transaction
from the traffic itself rather than from the command alone, so that a capture
which mixes Dual SPI and Quad SPI traffic decodes without the mode having to be
set by hand.

The command, address and data phases each run on 1, 2 or 4 lines, and the
decoder follows the line count it sees.''',
    },
    'zh_CN': {
        'desc': '全双工、同步、串行总线，兼容双线 SPI 与四线 SPI 接口。',
        'longname': '智能 QSPI',
        'doc': '''Smart QSPI 是 QSPI 的一个变体：它从总线上的实际信号判断一次事务的
线宽，而不只看命令字，因此一段同时混有双线 SPI 与四线 SPI 的抓包无需手工
设定模式也能正确解析。

命令、地址、数据三个阶段各自可能跑在 1 线、2 线或 4 线上，解码器跟随它
实际看到的线数。''',
    },
    'de_DE': {
        'desc': 'Vollduplex-, synchrone, serielle Busschnittstelle, kompatibel zu Dual-SPI- und Quad-SPI-Schnittstellen.',
        'longname': 'Smart QSPI',
        'doc': '''Smart QSPI ist eine Variante von QSPI, die die Breite einer Transaktion
aus dem Verkehr selbst erkennt und nicht allein aus dem Befehl. Eine Aufzeichnung,
die Dual-SPI- und Quad-SPI-Verkehr mischt, lässt sich daher ohne manuell
gesetzten Modus decodieren.

Befehls-, Adress- und Datenphase laufen jeweils auf 1, 2 oder 4 Leitungen; der
Decoder folgt der Anzahl, die er sieht.''',
    },
    'es_MX': {
        'desc': 'Bus serie síncrono, dúplex completo, compatible con interfaces Dual SPI y Quad SPI.',
        'longname': 'Smart QSPI',
        'doc': '''Smart QSPI es una variante de QSPI que deduce el ancho de una transacción
del propio tráfico y no solo del comando, de modo que una captura que mezcla
tráfico Dual SPI y Quad SPI se decodifica sin fijar el modo a mano.

Las fases de comando, dirección y datos corren cada una por 1, 2 o 4 líneas, y
el decodificador sigue el número de líneas que ve.''',
    },
    'ru_RU': {
        'desc': 'Полнодуплексная, синхронная последовательная шина, совместимая с интерфейсами Dual SPI и Quad SPI.',
        'longname': 'Smart QSPI',
        'doc': '''Smart QSPI — вариант QSPI, который определяет разрядность транзакции по
самому трафику, а не только по команде, поэтому запись, где смешаны Dual SPI и
Quad SPI, разбирается без ручного выставления режима.

Фазы команды, адреса и данных идут каждая по 1, 2 или 4 линиям, и декодер
следует тому числу линий, которое видит.''',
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
