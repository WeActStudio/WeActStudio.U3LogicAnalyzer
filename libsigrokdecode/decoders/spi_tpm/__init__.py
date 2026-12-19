##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2021 ghecko - Jordan Ovrè <ghecko78@gmail.com>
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
This decoder stacks on top of the 'spi' PD and decodes TPM transactions.
It also extracts the BitLocker Volume Master Key (VMK) automatically.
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
        'desc': 'Parses TPM transactions from the SPI bus, with automatic VMK extraction for BitLocker.',
        'longname': 'SPI TPM transactions',
        'doc': '''This decoder stacks on top of the 'spi' PD and decodes TPM transactions.
It also extracts the BitLocker Volume Master Key (VMK) automatically.''',
    },
    'zh_CN': {
        'desc': '从 SPI 总线解析 TPM 事务，并可自动提取 BitLocker 的 VMK。',
        'longname': 'SPI TPM 事务',
        'doc': '''本解码器叠在 spi 解码器之上，解析 TPM 事务。
它还能自动提取 BitLocker 的卷主密钥（VMK）。''',
    },
    'de_DE': {
        'desc': 'Wertet TPM-Transaktionen vom SPI-Bus aus, mit automatischer VMK-Extraktion für BitLocker.',
        'longname': 'SPI-TPM-Transaktionen',
        'doc': '''Dieser Decoder setzt auf dem SPI-Decoder auf und decodiert
TPM-Transaktionen. Er extrahiert zudem automatisch den BitLocker Volume Master
Key (VMK).''',
    },
    'es_MX': {
        'desc': 'Analiza transacciones TPM del bus SPI, con extracción automática de la VMK para BitLocker.',
        'longname': 'Transacciones TPM por SPI',
        'doc': '''Este decodificador se apila sobre el decodificador SPI y decodifica
transacciones TPM. También extrae automáticamente la clave maestra de volumen
(VMK) de BitLocker.''',
    },
    'ru_RU': {
        'desc': 'Разбирает транзакции TPM с шины SPI с автоматическим извлечением VMK для BitLocker.',
        'longname': 'Транзакции TPM по SPI',
        'doc': '''Этот декодер работает поверх декодера SPI и разбирает транзакции TPM.
Он также автоматически извлекает главный ключ тома (VMK) BitLocker.''',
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
