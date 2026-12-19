##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2021 Quard <2014500726@smail.xtu.edu.cn>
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

'''
The Auto-Negotiation specification includes reception, arbitration,
and transmission of normal link pulses (NLPs).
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
        'desc': 'ETH auto-negotiation protocol.',
        'longname': 'ETH Auto Negotiation',
        'doc': '''The Auto-Negotiation specification includes reception, arbitration,
and transmission of normal link pulses (NLPs).''',
    },
    'zh_CN': {
        'desc': '以太网自协商协议。',
        'longname': '以太网自协商',
        'doc': '''自协商规范包含正常链路脉冲（NLP）的接收、仲裁与发送。

两端设备通过这些脉冲交换各自支持的能力集合，协商出双方都能工作的
速率与双工方式。''',
    },
    'de_DE': {
        'desc': 'Ethernet-Autonegotiation-Protokoll.',
        'longname': 'Ethernet-Autonegotiation',
        'doc': '''Die Autonegotiation-Spezifikation umfasst Empfang, Arbitration und
Senden von Normal Link Pulses (NLPs).''',
    },
    'es_MX': {
        'desc': 'Protocolo de autonegociación Ethernet.',
        'longname': 'Autonegociación Ethernet',
        'doc': '''La especificación de autonegociación incluye la recepción, el arbitraje
y la transmisión de pulsos de enlace normales (NLP).''',
    },
    'ru_RU': {
        'desc': 'Протокол автосогласования Ethernet.',
        'longname': 'Автосогласование Ethernet',
        'doc': '''Спецификация автосогласования включает приём, арбитраж и передачу
импульсов нормальной связи (NLP).''',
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
