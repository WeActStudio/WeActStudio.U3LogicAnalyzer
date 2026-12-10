##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2018 Steve R <steversig@virginmedia.com>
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
        'desc': 'OOK visualisation in various formats.',
        'longname': 'On-off keying visualisation',
        'doc': '''
This decoder stacks on top of the 'ook' PD and visualizes protocol details
in various ways.
''',
    },
    'zh_CN': {
        'desc': '以多种形式可视化 OOK 数据。',
        'longname': '开关键控可视化',
        'doc': '''
本解码器叠加在「ook」协议解码器之上，以多种方式可视化协议细节。
''',
    },
    'de_DE': {
        'desc': 'OOK-Visualisierung in verschiedenen Formaten.',
        'longname': 'On-Off-Keying-Visualisierung',
        'doc': '''
Dieser Decoder arbeitet auf dem 'ook'-Protokoll-Decoder und stellt Protokolldetails auf verschiedene Weise dar.
''',
    },
    'ru_RU': {
        'desc': 'Визуализация OOK в различных форматах.',
        'longname': 'визуализация амплитудной манипуляции',
        'doc': '''
Этот декодер работает поверх декодера протокола «ook» и различными способами визуализирует детали протокола.
''',
    },
    'es_MX': {
        'desc': 'Visualización de OOK en varios formatos.',
        'longname': 'visualización de modulación on-off',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «ook» y visualiza los detalles del protocolo de varias formas.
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
