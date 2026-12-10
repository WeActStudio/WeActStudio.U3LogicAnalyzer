##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Torsten Duwe <duwe@suse.de>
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
        'desc': 'Analog level encoded in duty cycle percentage.',
        'longname': 'Pulse-width modulation',
        'doc': '''
Pulse-width modulation (PWM) a.k.a pulse-duration modulation (PDM) decoder.
''',
    },
    'zh_CN': {
        'desc': '以占空比百分比编码的模拟电平。',
        'longname': '脉宽调制',
        'doc': '''
脉宽调制（PWM），又称脉冲宽度调制（PDM）解码器。
''',
    },
    'de_DE': {
        'desc': 'Im Tastverhältnis kodierter Analogpegel.',
        'longname': 'Pulsweitenmodulation',
        'doc': '''
Decoder für Pulsweitenmodulation (PWM), auch Pulsdauermodulation (PDM) genannt.
''',
    },
    'ru_RU': {
        'desc': 'Аналоговый уровень, закодированный скважностью.',
        'longname': 'широтно-импульсная модуляция',
        'doc': '''
Декодер широтно-импульсной модуляции (ШИМ), она же импульсно-длительная модуляция (PDM).
''',
    },
    'es_MX': {
        'desc': 'Nivel analógico codificado en porcentaje de ciclo de trabajo.',
        'longname': 'modulación por ancho de pulso',
        'doc': '''
Decodificador de modulación por ancho de pulso (PWM), también llamada modulación por duración de pulso (PDM).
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
