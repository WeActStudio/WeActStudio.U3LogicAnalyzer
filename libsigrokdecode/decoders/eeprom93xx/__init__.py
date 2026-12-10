##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2017 Kevin Redon <kingkevin@cuvoodoo.info>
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
        'desc': '93xx series Microwire EEPROM protocol.',
        'longname': '93xx Microwire EEPROM',
        'doc': '''
This decoder stacks on top of the 'microwire' PD and decodes the 93xx EEPROM
specific instructions.

The implemented instructions come from the STMicroelectronics M93Cx6 EEPROM
datasheet. They are compatible with the Atmel AT93Cxx EEPROM with slightly
different names.

Warning: Other EEPROMs using Microwire might have different operation codes
and instructions.
''',
    },
    'zh_CN': {
        'desc': '93xx 系列 Microwire EEPROM 协议。',
        'doc': '''
本解码器叠加在「microwire」协议解码器之上，用于解码 93xx EEPROM 专有的指令。

已实现的指令取自 STMicroelectronics M93Cx6 EEPROM 数据手册。这些指令与 Atmel AT93Cxx EEPROM 兼容，只是名称略有差别。

注意：其他采用 Microwire 的 EEPROM 可能使用不同的操作码与指令。
''',
    },
    'de_DE': {
        'desc': 'Microwire-EEPROM-Protokoll der 93xx-Serie.',
        'doc': '''
Dieser Decoder arbeitet auf dem 'microwire'-Protokoll-Decoder und dekodiert die spezifischen Befehle der 93xx-EEPROMs.

Die implementierten Befehle stammen aus dem Datenblatt des STMicroelectronics M93Cx6. Sie sind mit dem Atmel AT93Cxx kompatibel, tragen dort aber leicht abweichende Namen.

Warnung: Andere EEPROMs mit Microwire können andere Operationscodes und Befehle verwenden.
''',
    },
    'ru_RU': {
        'desc': 'Протокол EEPROM Microwire серии 93xx.',
        'doc': '''
Этот декодер работает поверх декодера протокола «microwire» и декодирует специфические команды EEPROM серии 93xx.

Реализованные команды взяты из документации на STMicroelectronics M93Cx6. Они совместимы с Atmel AT93Cxx, но называются несколько иначе.

Внимание: другие EEPROM с интерфейсом Microwire могут использовать иные коды операций и команды.
''',
    },
    'es_MX': {
        'desc': 'Protocolo EEPROM Microwire de la serie 93xx.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «microwire» y decodifica las instrucciones específicas de las EEPROM de la serie 93xx.

Las instrucciones implementadas proceden de la hoja de datos del STMicroelectronics M93Cx6. Son compatibles con la EEPROM Atmel AT93Cxx, con nombres ligeramente distintos.

Advertencia: otras EEPROM que usan Microwire pueden tener códigos de operación e instrucciones diferentes.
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
