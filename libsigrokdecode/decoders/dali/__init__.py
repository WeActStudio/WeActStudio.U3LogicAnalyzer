##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Jeremy Swanson <jeremy@rakocontrols.com>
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
## along with this program.  If not, see <http://www.gnu.org/licenses/>.
##

import os

_TEXTS = {
    'en': {
        'desc': 'Digital Addressable Lighting Interface (DALI) protocol.',
        'longname': 'Digital Addressable Lighting Interface',
        'doc': '''
DALI is a biphase/manchester based lighting control protocol.
''',
    },
    'zh_CN': {
        'desc': '数字可寻址照明接口（DALI）协议。',
        'longname': '数字可寻址照明接口',
        'doc': '''
DALI 是一种基于双相／曼彻斯特编码的照明控制协议。
''',
    },
    'de_DE': {
        'desc': 'Digital Addressable Lighting Interface (DALI).',
        'longname': 'Digital Addressable Lighting Interface',
        'doc': '''
DALI ist ein auf Biphase-/Manchester-Kodierung basierendes Lichtsteuerprotokoll.
''',
    },
    'ru_RU': {
        'desc': 'Протокол Digital Addressable Lighting Interface (DALI).',
        'longname': 'цифровой адресуемый интерфейс освещения',
        'doc': '''
DALI — протокол управления освещением на основе двухфазного кодирования (Манчестер).
''',
    },
    'es_MX': {
        'desc': 'Protocolo Digital Addressable Lighting Interface (DALI).',
        'longname': 'interfaz de iluminación digital direccionable',
        'doc': '''
DALI es un protocolo de control de iluminación basado en codificación bifásica/Manchester.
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
