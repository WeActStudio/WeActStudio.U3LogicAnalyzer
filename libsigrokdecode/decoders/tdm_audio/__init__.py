##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019 Ben Dooks <ben.dooks@codethink.co.uk>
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
        'desc': 'TDM multi-channel audio protocol.',
        'longname': 'Time division multiplex audio',
        'doc': '''
TDM Audio is an audio serial bus for moving audio data between devices
(usually on the same board) which can carry one or more channels of data.
''',
    },
    'zh_CN': {
        'desc': 'TDM 多通道音频协议。',
        'longname': '时分复用音频',
        'doc': '''
TDM Audio 是一种用于在设备之间（通常在同一块板上）传输音频数据的音频串行总线，可承载一路或多路通道的数据。
''',
    },
    'de_DE': {
        'desc': 'TDM-Mehrkanal-Audioprotokoll.',
        'longname': 'Zeitmultiplex-Audio',
        'doc': '''
TDM Audio ist ein Audio-Serienbus zur Übertragung von Audiodaten zwischen Geräten (üblicherweise auf derselben Platine), der einen oder mehrere Datenkanäle führen kann.
''',
    },
    'ru_RU': {
        'desc': 'Многоканальный аудиопротокол TDM.',
        'longname': 'аудио с временным разделением каналов',
        'doc': '''
TDM Audio — аудиопоследовательная шина для передачи аудиоданных между устройствами (обычно на одной плате), способная нести один или несколько каналов данных.
''',
    },
    'es_MX': {
        'desc': 'Protocolo de audio multicanal TDM.',
        'longname': 'audio con multiplexación por división de tiempo',
        'doc': '''
TDM Audio es un bus serie de audio para transferir datos de audio entre dispositivos (normalmente en la misma placa) que puede transportar uno o varios canales de datos.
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
