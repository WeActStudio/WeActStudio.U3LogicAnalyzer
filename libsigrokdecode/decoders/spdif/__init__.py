##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Guenther Wenninger <robin@bitschubbser.org>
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
        'desc': 'Serial bus for connecting digital audio devices.',
        'longname': 'Sony/Philips Digital Interface Format',
        'doc': '''
S/PDIF (Sony/Philips Digital Interface Format) is a serial bus for
transmitting audio data.
''',
    },
    'zh_CN': {
        'desc': '用于连接数字音频设备的串行总线。',
        'longname': 'Sony/Philips 数字接口格式',
        'doc': '''
S/PDIF（Sony/Philips 数字接口格式）是一种用于传输音频数据的串行总线。
''',
    },
    'de_DE': {
        'desc': 'Serienbus zum Anschluss digitaler Audiogeräte.',
        'longname': 'Sony/Philips Digital Interface Format',
        'doc': '''
S/PDIF (Sony/Philips Digital Interface Format) ist ein Serienbus zur Übertragung von Audiodaten.
''',
    },
    'ru_RU': {
        'desc': 'Последовательная шина для подключения цифровых аудиоустройств.',
        'longname': 'формат цифрового интерфейса Sony/Philips',
        'doc': '''
S/PDIF (Sony/Philips Digital Interface Format) — последовательная шина для передачи аудиоданных.
''',
    },
    'es_MX': {
        'desc': 'Bus serie para conectar dispositivos de audio digital.',
        'longname': 'formato de interfaz digital Sony/Philips',
        'doc': '''
S/PDIF (Sony/Philips Digital Interface Format) es un bus serie para transmitir datos de audio.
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
