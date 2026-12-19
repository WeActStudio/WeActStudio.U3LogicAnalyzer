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

'''
The C2 interface is a two-wire, half-duplex, synchronous serial bus
used by Silicon Labs microcontrollers for in-system programming and
debugging.

It carries a bidirectional data line (C2D) and a clock line (C2CK). Commands,
register addresses and data travel in both directions on the same data line,
so a decode is only complete when both directions are present.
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
        'desc': 'Half-duplex, synchronous, serial bus.',
        'longname': 'Silabs C2 Interface',
        'doc': '''The C2 interface is a two-wire, half-duplex, synchronous serial bus
used by Silicon Labs microcontrollers for in-system programming and
debugging.

It carries a bidirectional data line (C2D) and a clock line (C2CK). Commands,
register addresses and data travel in both directions on the same data line,
so a decode is only complete when both directions are present.''',
    },
    'zh_CN': {
        'desc': '半双工、同步、串行总线。',
        'longname': 'Silabs C2 接口',
        'doc': '''C2 接口是 Silicon Labs 单片机用于在线编程与调试的两线制
半双工同步串行总线。

它由一根双向数据线（C2D）和一根时钟线（C2CK）组成。命令、寄存器地址
与数据在同一条数据线上双向传输，因此只有两个方向都在时解码才完整。''',
    },
    'de_DE': {
        'desc': 'Halbduplex-, synchrone, serielle Busschnittstelle.',
        'longname': 'Silabs-C2-Schnittstelle',
        'doc': '''Die C2-Schnittstelle ist ein zweidrahtiger, halbduplexer, synchroner
serieller Bus, den Mikrocontroller von Silicon Labs zur In-System-Programmierung
und zum Debuggen verwenden.

Er führt eine bidirektionale Datenleitung (C2D) und eine Taktleitung (C2CK).
Befehle, Registeradressen und Daten laufen in beide Richtungen über dieselbe
Datenleitung, daher ist ein Dekodat erst vollständig, wenn beide Richtungen
vorliegen.''',
    },
    'es_MX': {
        'desc': 'Bus serie síncrono, semidúplex.',
        'longname': 'Interfaz C2 de Silabs',
        'doc': '''La interfaz C2 es un bus serie síncrono y semidúplex de dos hilos que
los microcontroladores de Silicon Labs usan para programación en circuito y
depuración.

Lleva una línea de datos bidireccional (C2D) y una línea de reloj (C2CK). Los
comandos, las direcciones de registro y los datos viajan en ambos sentidos por
la misma línea de datos, así que la decodificación solo está completa cuando
están presentes las dos direcciones.''',
    },
    'ru_RU': {
        'desc': 'Полудуплексная, синхронная, последовательная шина.',
        'longname': 'Интерфейс C2 (Silabs)',
        'doc': '''Интерфейс C2 — двухпроводная полудуплексная синхронная
последовательная шина, которую микроконтроллеры Silicon Labs используют для
внутрисхемного программирования и отладки.

Он содержит двунаправленную линию данных (C2D) и линию тактового сигнала
(C2CK). Команды, адреса регистров и данные передаются в обе стороны по одной
и той же линии данных, поэтому разбор полон только тогда, когда есть оба
направления.''',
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
