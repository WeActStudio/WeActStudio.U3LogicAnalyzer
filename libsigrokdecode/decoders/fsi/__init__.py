##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2020 Raptor Engineering, LLC <support@raptorengineering.com>
##
## This program is free software: you can redistribute it and/or modify
## it under the terms of the GNU Affero General Public License as
## published by the Free Software Foundation, either version 3 of the
## License, or (at your option) any later version.
##
## This program is distributed in the hope that it will be useful,
## but WITHOUT ANY WARRANTY; without even the implied warranty of
## MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
## GNU Affero General Public License for more details.
##
## You should have received a copy of the GNU Affero General Public License
## along with this program.  If not, see <https://www.gnu.org/licenses/>.
##

'''
FSI is a low level serial protocol used by various devices on OpenPOWER
systems such as the Raptor Talos II and Blackbird.
'''

##
## The panel shows the module docstring and the short description of the
## Decoder class as they are, so the language has to be put into place here.
## set_language() is what the frontend calls when the user changes language;
## the module also calls it once with the language the frontend started with.
##

import os

_TEXTS = {
    'en': {
        'desc': 'Protocol for FSI devices on Raptor OpenPOWER systems.',
        'longname': 'Flexible Service Interface',
        'doc': '''FSI is a low level serial protocol used by various devices on OpenPOWER
systems such as the Raptor Talos II and Blackbird.''',
    },
    'zh_CN': {
        'desc': 'Raptor OpenPOWER 系统上 FSI 设备的协议。',
        'longname': '灵活服务接口',
        'doc': '''FSI 是一种底层串行协议，用于 Raptor Talos II、Blackbird 等
OpenPOWER 系统上的多种设备。''',
    },
    'de_DE': {
        'desc': 'Protokoll für FSI-Geräte auf Raptor-OpenPOWER-Systemen.',
        'longname': 'Flexible Service Interface',
        'doc': '''FSI ist ein serielles Niederpegel-Protokoll, das verschiedene Geräte auf
OpenPOWER-Systemen wie dem Raptor Talos II und dem Blackbird verwenden.''',
    },
    'es_MX': {
        'desc': 'Protocolo para dispositivos FSI en sistemas Raptor OpenPOWER.',
        'longname': 'Interfaz de servicio flexible',
        'doc': '''FSI es un protocolo serie de bajo nivel que usan diversos dispositivos
en sistemas OpenPOWER como el Raptor Talos II y el Blackbird.''',
    },
    'ru_RU': {
        'desc': 'Протокол устройств FSI в системах Raptor OpenPOWER.',
        'longname': 'Flexible Service Interface',
        'doc': '''FSI — низкоуровневый последовательный протокол, используемый
различными устройствами в системах OpenPOWER, таких как Raptor Talos II
и Blackbird.''',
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
