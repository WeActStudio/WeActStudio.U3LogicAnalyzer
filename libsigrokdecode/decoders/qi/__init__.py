##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Josef Gajdusek <atx@atx.name>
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
        'desc': 'Protocol used by Qi receiver.',
        'longname': 'Qi charger protocol',
        'doc': '''
This decoder decodes demodulated data streams used by the Qi standard
for communication from the receiver to the charging station.
''',
    },
    'zh_CN': {
        'desc': 'Qi 接收端所使用的协议。',
        'longname': 'Qi 充电协议',
        'doc': '''
本解码器解码 Qi 标准中用于接收端向充电台通信的解调数据流。
''',
    },
    'de_DE': {
        'desc': 'Vom Qi-Empfänger verwendetes Protokoll.',
        'longname': 'Qi-Ladeprotokoll',
        'doc': '''
Dieser Decoder dekodiert die demodulierten Datenströme, die der Qi-Standard für die Kommunikation vom Empfänger zur Ladestation nutzt.
''',
    },
    'ru_RU': {
        'desc': 'Протокол, используемый приёмником Qi.',
        'longname': 'протокол зарядки Qi',
        'doc': '''
Этот декодер декодирует демодулированные потоки данных, которые стандарт Qi использует для связи приёмника с зарядной станцией.
''',
    },
    'es_MX': {
        'desc': 'Protocolo que utiliza el receptor Qi.',
        'longname': 'protocolo de carga Qi',
        'doc': '''
Este decodificador decodifica los flujos de datos demodulados que el estándar Qi emplea para la comunicación del receptor con la estación de carga.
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
