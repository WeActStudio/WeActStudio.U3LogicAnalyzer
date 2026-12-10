##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2020 Tom Flanagan <knio@zkpq.ca>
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
        'desc': 'Sony infrared remote control protocol (SIRC).',
        'longname': 'Sony IR (SIRC)',
        'doc': '''
Decoder for the Sony IR remote control protocol (SIRC).

https://www.sbprojects.net/knowledge/ir/sirc.php
''',
    },
    'zh_CN': {
        'desc': 'Sony 红外遥控协议（SIRC）。',
        'doc': '''
Sony 红外遥控协议（SIRC）解码器。

https://www.sbprojects.net/knowledge/ir/sirc.php
''',
    },
    'de_DE': {
        'desc': 'Sonys Infrarot-Fernbedienungsprotokoll (SIRC).',
        'doc': '''
Decoder für das Infrarot-Fernbedienungsprotokoll von Sony (SIRC).

https://www.sbprojects.net/knowledge/ir/sirc.php
''',
    },
    'ru_RU': {
        'desc': 'Протокол инфракрасного дистанционного управления Sony (SIRC).',
        'doc': '''
Декодер протокола инфракрасного дистанционного управления Sony (SIRC).

https://www.sbprojects.net/knowledge/ir/sirc.php
''',
    },
    'es_MX': {
        'desc': 'Protocolo de mando a distancia por infrarrojos de Sony (SIRC).',
        'doc': '''
Decodificador del protocolo de mando a distancia por infrarrojos de Sony (SIRC).

https://www.sbprojects.net/knowledge/ir/sirc.php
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
