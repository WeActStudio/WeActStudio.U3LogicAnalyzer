##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2012-2015 Uwe Hermann <uwe@hermann-uwe.de>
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
        'desc': 'xx25 series SPI (NOR) flash/EEPROM chip protocol.',
        'longname': 'SPI flash/EEPROM chips',
        'doc': '''
This decoder stacks on top of the 'spi' PD and decodes the xx25 series
SPI (NOR) flash chip protocol.

It currently supports the MX25L1605D/MX25L3205D/MX25L6405D.

Details:
http://www.macronix.com/QuickPlace/hq/PageLibrary4825740B00298A3B.nsf/h_Index/3F21BAC2E121E17848257639003A3146/$File/MX25L1605D-3205D-6405D-1.5.pdf
''',
    },
    'zh_CN': {
        'desc': 'xx25 系列 SPI（NOR）闪存／EEPROM 芯片协议。',
        'longname': 'SPI 闪存与 EEPROM 芯片',
        'doc': '''
本解码器叠加在「spi」协议解码器之上，用于解码 xx25 系列 SPI（NOR）闪存芯片协议。

目前支持 MX25L1605D/MX25L3205D/MX25L6405D。

详情：
http://www.macronix.com/QuickPlace/hq/PageLibrary4825740B00298A3B.nsf/h_Index/3F21BAC2E121E17848257639003A3146/$File/MX25L1605D-3205D-6405D-1.5.pdf
''',
    },
    'de_DE': {
        'desc': 'Protokoll der SPI-(NOR-)Flash-/EEPROM-Chips der xx25-Serie.',
        'longname': 'SPI-Flash- und EEPROM-Chips',
        'doc': '''
Dieser Decoder arbeitet auf dem 'spi'-Protokoll-Decoder und dekodiert das Protokoll der SPI-(NOR-)Flash-Chips der xx25-Serie.

Derzeit werden MX25L1605D, MX25L3205D und MX25L6405D unterstützt.

Details:
http://www.macronix.com/QuickPlace/hq/PageLibrary4825740B00298A3B.nsf/h_Index/3F21BAC2E121E17848257639003A3146/$File/MX25L1605D-3205D-6405D-1.5.pdf
''',
    },
    'ru_RU': {
        'desc': 'Протокол микросхем флеш-памяти и EEPROM xx25 с интерфейсом SPI (NOR).',
        'longname': 'микросхемы флеш-памяти и EEPROM с SPI',
        'doc': '''
Этот декодер работает поверх декодера протокола «spi» и декодирует протокол микросхем флеш-памяти (NOR) с интерфейсом SPI серии xx25.

В настоящее время поддерживаются MX25L1605D, MX25L3205D и MX25L6405D.

Подробности:
http://www.macronix.com/QuickPlace/hq/PageLibrary4825740B00298A3B.nsf/h_Index/3F21BAC2E121E17848257639003A3146/$File/MX25L1605D-3205D-6405D-1.5.pdf
''',
    },
    'es_MX': {
        'desc': 'Protocolo de los chips de memoria flash y EEPROM xx25 con SPI (NOR).',
        'longname': 'chips de memoria flash y EEPROM con SPI',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «spi» y decodifica el protocolo de los chips de memoria flash (NOR) con SPI de la serie xx25.

Actualmente admite MX25L1605D, MX25L3205D y MX25L6405D.

Detalles:
http://www.macronix.com/QuickPlace/hq/PageLibrary4825740B00298A3B.nsf/h_Index/3F21BAC2E121E17848257639003A3146/$File/MX25L1605D-3205D-6405D-1.5.pdf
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
