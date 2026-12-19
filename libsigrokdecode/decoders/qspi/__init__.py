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
QSPI (Quad Serial Peripheral Interface) extends SPI to four data lines,
so that a command, an address and a block of data can travel four bits at a
time.

A transaction starts with a command on a single line and then switches to
1, 2 or 4 data lines for the address and for the payload; how many are used is
part of the command. This decoder stacks on top of the 'spi' PD and follows that
switch.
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
        'desc': 'Full-duplex, synchronous, serial bus.',
        'longname': 'Quad Serial Peripheral Interface',
        'doc': '''QSPI (Quad Serial Peripheral Interface) extends SPI to four data lines,
so that a command, an address and a block of data can travel four bits at a
time.

A transaction starts with a command on a single line and then switches to
1, 2 or 4 data lines for the address and for the payload; how many are used is
part of the command. This decoder stacks on top of the 'spi' PD and follows that
switch.''',
    },
    'zh_CN': {
        'desc': '全双工、同步、串行总线。',
        'longname': '四线串行外设接口',
        'doc': '''QSPI（四线串行外设接口）把 SPI 扩展到四条数据线，命令、地址和
数据块因此可以一次传输四位。

一次事务先以单线发送命令，随后按命令中指定的线宽切换到 1 线、2 线或
4 线来传地址与数据。本解码器叠在 spi 解码器之上，跟随这一线宽切换。''',
    },
    'de_DE': {
        'desc': 'Vollduplex-, synchrone, serielle Busschnittstelle.',
        'longname': 'Quad Serial Peripheral Interface',
        'doc': '''QSPI (Quad Serial Peripheral Interface) erweitert SPI um vier Datenleitungen,
sodass ein Befehl, eine Adresse und ein Datenblock jeweils vier Bit gleichzeitig
übertragen werden können.

Eine Transaktion beginnt mit einem Befehl auf einer Leitung und wechselt dann
für Adresse und Nutzdaten auf 1, 2 oder 4 Datenleitungen; wie viele es sind,
steht im Befehl. Dieser Decoder setzt auf dem SPI-Decoder auf und folgt diesem
Wechsel.''',
    },
    'es_MX': {
        'desc': 'Bus serie síncrono, dúplex completo.',
        'longname': 'Interfaz periférica serie cuádruple',
        'doc': '''QSPI (Quad Serial Peripheral Interface) amplía SPI a cuatro líneas de
datos, de modo que un comando, una dirección y un bloque de datos pueden viajar
de cuatro en cuatro bits.

Una transacción empieza con un comando por una sola línea y luego pasa a 1, 2 o
4 líneas de datos para la dirección y la carga útil; cuántas se usan forma parte
del comando. Este decodificador se apila sobre el decodificador SPI y sigue ese
cambio.''',
    },
    'ru_RU': {
        'desc': 'Полнодуплексная, синхронная, последовательная шина.',
        'longname': 'Quad Serial Peripheral Interface',
        'doc': '''QSPI (Quad Serial Peripheral Interface) расширяет SPI до четырёх линий
данных, поэтому команда, адрес и блок данных могут передаваться по четыре
бита за раз.

Транзакция начинается с команды по одной линии, а затем для адреса и полезной
нагрузки переключается на 1, 2 или 4 линии данных; сколько именно — задаётся
в команде. Этот декодер работает поверх декодера SPI и отслеживает это
переключение.''',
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
