##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2013 Matt Ranostay <mranostay@gmail.com>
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
        'desc': 'Dallas DS1307 realtime clock module protocol.',
        'longname': 'Dallas DS1307',
        'doc': '''
This decoder stacks on top of the 'i2c' PD and decodes the Dallas DS1307
real-time clock (RTC) specific registers and commands.
''',
    },
    'zh_CN': {
        'desc': 'Dallas DS1307 实时时钟模块协议。',
        'doc': '''
本解码器叠加在「i2c」协议解码器之上，用于解码 Dallas DS1307 实时时钟（RTC）专有的寄存器与命令。
''',
    },
    'de_DE': {
        'desc': 'Protokoll des Echtzeituhr-Moduls Dallas DS1307.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'i2c'-Protokoll-Decoder und dekodiert die spezifischen Register und Befehle der Echtzeituhr (RTC) Dallas DS1307.
''',
    },
    'ru_RU': {
        'desc': 'Протокол модуля часов реального времени Dallas DS1307.',
        'doc': '''
Этот декодер работает поверх декодера протокола «i2c» и декодирует регистры и команды часов реального времени (RTC) Dallas DS1307.
''',
    },
    'es_MX': {
        'desc': 'Protocolo del módulo de reloj en tiempo real Dallas DS1307.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «i2c» y decodifica los registros y comandos específicos del reloj en tiempo real (RTC) Dallas DS1307.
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
