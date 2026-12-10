##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Shirow Miura <shirowmiura@gmail.com>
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
        'desc': 'Annotate signature of logic patterns.',
        'longname': 'Signature analysis',
        'doc': '''
Signature analysis function for troubleshooting logic circuits.
This generates the same signature as Hewlett-Packard 5004A.
''',
    },
    'zh_CN': {
        'desc': '标注逻辑图样的特征签名。',
        'longname': '特征签名分析',
        'doc': '''
用于排查逻辑电路故障的特征签名分析功能。它生成的签名与 Hewlett-Packard 5004A 相同。
''',
    },
    'de_DE': {
        'desc': 'Zeichnet die Signatur logischer Muster aus.',
        'longname': 'Signaturanalyse',
        'doc': '''
Signaturanalysefunktion zur Fehlersuche in Logikschaltungen. Sie erzeugt dieselbe Signatur wie der Hewlett-Packard 5004A.
''',
    },
    'ru_RU': {
        'desc': 'Аннотирование сигнатуры логических шаблонов.',
        'longname': 'сигнатурный анализ',
        'doc': '''
Функция сигнатурного анализа для поиска неисправностей логических схем. Она формирует ту же сигнатуру, что и Hewlett-Packard 5004A.
''',
    },
    'es_MX': {
        'desc': 'Anota la firma de patrones lógicos.',
        'longname': 'análisis de firma',
        'doc': '''
Función de análisis de firma para localizar averías en circuitos lógicos. Genera la misma firma que el Hewlett-Packard 5004A.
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
