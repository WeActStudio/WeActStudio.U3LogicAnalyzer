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
        'desc': 'Protocol for low-bandwidth devices on PC mainboards.',
        'longname': 'Low Pin Count',
        'doc': '''
LPC (Low Pin Count) is a protocol for low-bandwidth devices used on
some PC mainboards, such as the "BIOS chip" or the so-called "Super I/O".
''',
    },
    'zh_CN': {
        'desc': '个人计算机主板上低带宽设备所用的协议。',
        'longname': '低引脚数总线',
        'doc': '''
LPC（Low Pin Count）是一种用于个人计算机主板上低带宽设备的协议，例如「BIOS 芯片」或所谓的「超级 I/O」。
''',
    },
    'de_DE': {
        'desc': 'Protokoll für Geräte mit geringer Bandbreite auf PC-Hauptplatinen.',
        'longname': 'Low Pin Count',
        'doc': '''
LPC (Low Pin Count) ist ein Protokoll für Geräte mit geringer Bandbreite auf manchen PC-Hauptplatinen, etwa den "BIOS-Chip" oder das sogenannte "Super-I/O".
''',
    },
    'ru_RU': {
        'desc': 'Протокол для устройств с малой пропускной способностью на материнских платах ПК.',
        'longname': 'шина с малым числом выводов',
        'doc': '''
LPC (Low Pin Count) — протокол для устройств с малой пропускной способностью, применяемых на некоторых материнских платах ПК, например для «микросхемы BIOS» или так называемого «Super I/O».
''',
    },
    'es_MX': {
        'desc': 'Protocolo para dispositivos de bajo ancho de banda en placas base de PC.',
        'longname': 'bus de bajo número de pines',
        'doc': '''
LPC (Low Pin Count) es un protocolo para dispositivos de bajo ancho de banda que se usan en algunas placas base de PC, como el «chip de BIOS» o el denominado «Super I/O».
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
