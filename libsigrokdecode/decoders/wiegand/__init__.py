##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2016 Sean Burford <sburford@google.com>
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
        'desc': 'Wiegand interface for electronic entry systems.',
        'longname': 'Wiegand interface',
        'doc': '''
The Wiegand interface is a de facto wiring standard commonly used to connect
a card swipe mechanism to the rest of an electronic entry system.

Details:
https://en.wikipedia.org/wiki/Wiegand_interface
''',
    },
    'zh_CN': {
        'desc': '电子门禁系统的 Wiegand 接口。',
        'longname': '韦根接口',
        'doc': '''
Wiegand 接口是一种事实上的接线标准，常用于把刷卡机构连接到电子门禁系统的其余部分。

详情：
https://en.wikipedia.org/wiki/Wiegand_interface
''',
    },
    'de_DE': {
        'desc': 'Wiegand-Schnittstelle für elektronische Zutrittssysteme.',
        'longname': 'Wiegand-Schnittstelle',
        'doc': '''
Die Wiegand-Schnittstelle ist ein De-facto-Verdrahtungsstandard, der üblicherweise ein Kartenlesegerät mit dem übrigen Teil eines elektronischen Zutrittssystems verbindet.

Details:
https://en.wikipedia.org/wiki/Wiegand_interface
''',
    },
    'ru_RU': {
        'desc': 'Интерфейс Wiegand для электронных систем доступа.',
        'longname': 'интерфейс Wiegand',
        'doc': '''
Интерфейс Wiegand — фактически сложившийся стандарт проводного подключения, обычно используемый для соединения считывателя карт с остальной частью электронной системы контроля доступа.

Подробности:
https://en.wikipedia.org/wiki/Wiegand_interface
''',
    },
    'es_MX': {
        'desc': 'Interfaz Wiegand para sistemas de control de acceso electrónicos.',
        'longname': 'interfaz Wiegand',
        'doc': '''
La interfaz Wiegand es un estándar de cableado de facto que se usa habitualmente para conectar un lector de tarjetas con el resto de un sistema de control de acceso electrónico.

Detalles:
https://en.wikipedia.org/wiki/Wiegand_interface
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
