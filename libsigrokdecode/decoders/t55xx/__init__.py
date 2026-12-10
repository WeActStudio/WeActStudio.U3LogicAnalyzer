##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Benjamin Larsson <benjamin@southpole.se>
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
        'desc': 'T55xx 100-150kHz RFID protocol.',
        'longname': 'RFID T55xx',
        'doc': '''
T55xx is a 100-150kHz RFID protocol according to the Atmel e555x
downlink/write protocol (pulse interval coding).
''',
    },
    'zh_CN': {
        'desc': 'T55xx 100–150 kHz RFID 协议。',
        'doc': '''
T55xx 是一种遵循 Atmel e555x 下行／写入协议（脉冲间隔编码）的 100–150 kHz RFID 协议。
''',
    },
    'de_DE': {
        'desc': 'T55xx-RFID-Protokoll für 100–150 kHz.',
        'doc': '''
T55xx ist ein RFID-Protokoll für 100–150 kHz nach dem Downlink-/Schreibprotokoll des Atmel e555x (Pulsintervallkodierung).
''',
    },
    'ru_RU': {
        'desc': 'Протокол RFID T55xx, 100–150 кГц.',
        'doc': '''
T55xx — протокол RFID диапазона 100–150 кГц, соответствующий протоколу нисходящей передачи и записи Atmel e555x (кодирование интервалами между импульсами).
''',
    },
    'es_MX': {
        'desc': 'Protocolo RFID T55xx de 100–150 kHz.',
        'doc': '''
T55xx es un protocolo RFID de 100–150 kHz conforme al protocolo de enlace descendente y escritura del Atmel e555x (codificación por intervalo entre pulsos).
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
