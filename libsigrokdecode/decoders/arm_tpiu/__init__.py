##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2015 Petteri Aimonen <jpa@sigrok.mail.kapsi.fi>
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
        'desc': 'Filter TPIU formatted trace data into separate streams.',
        'longname': 'ARM Trace Port Interface Unit',
        'doc': '''
This decoder stacks on top of the 'uart' PD and decodes the frame format
of ARMv7m Trace Port Interface Unit.

It filters the data coming from various trace sources (such as ARMv7m ITM
and ETM blocks) into separate streams that can be further decoded by other PDs.
''',
    },
    'zh_CN': {
        'desc': '将 TPIU 格式的跟踪数据分离为独立数据流。',
        'longname': 'ARM 跟踪端口接口单元',
        'doc': '''
本解码器叠加在「uart」协议解码器之上，用于解码 ARMv7M 跟踪端口接口单元（TPIU）的帧格式。

它将来自各类跟踪源（例如 ARMv7M ITM 与 ETM 单元）的数据分离为独立数据流，供其他协议解码器进一步解码。
''',
    },
    'de_DE': {
        'desc': 'Trennt TPIU-formatierte Tracedaten in getrennte Datenströme.',
        'longname': 'ARM Trace-Port-Schnittstelleneinheit',
        'doc': '''
Dieser Decoder arbeitet auf dem 'uart'-Protokoll-Decoder und dekodiert das Frame-Format der ARMv7m Trace Port Interface Unit.

Er trennt die Daten verschiedener Trace-Quellen (etwa ARMv7m ITM- und ETM-Blöcke) in getrennte Datenströme, die von weiteren Protokoll-Decodern ausgewertet werden können.
''',
    },
    'ru_RU': {
        'desc': 'Разделение трассировочных данных формата TPIU на отдельные потоки.',
        'longname': 'блок интерфейса трассировочного порта ARM',
        'doc': '''
Этот декодер работает поверх декодера протокола «uart» и декодирует формат кадров ARMv7m Trace Port Interface Unit.

Он разделяет данные от различных источников трассировки (например, блоков ARMv7m ITM и ETM) на отдельные потоки, которые могут далее декодироваться другими декодерами протоколов.
''',
    },
    'es_MX': {
        'desc': 'Separa los datos de traza con formato TPIU en flujos independientes.',
        'longname': 'unidad de interfaz de puerto de traza ARM',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «uart» y decodifica el formato de trama de la ARMv7m Trace Port Interface Unit.

Separa los datos procedentes de distintas fuentes de traza (como los bloques ARMv7m ITM y ETM) en flujos independientes que otros decodificadores de protocolo pueden seguir decodificando.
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
