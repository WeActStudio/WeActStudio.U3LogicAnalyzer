##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2019-2020 Benjamin Vernoux <bvernoux@gmail.com>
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
        'desc': 'High performance NFC universal device and EMVCo reader protocol.',
        'longname': 'STMicroelectronics ST25R39xx',
        'doc': '''
This decoder stacks on top of the SPI PD and decodes the st25r39xx High performance NFC universal device and EMVCo reader protocol (SPI mode).

It has been successfully tested with the st25r3916, other chips of this family may or may not be fully supported but not been verified.

Please note that the SPI interface uses clock polarity 0 and clock phase 1, which is not the default setting.

Details:
https://www.st.com/resource/en/datasheet/st25r3916.pdf
''',
    },
    'zh_CN': {
        'desc': '高性能 NFC 通用器件与 EMVCo 读卡器协议。',
        'doc': '''
本解码器叠加在 SPI 协议解码器之上，用于解码 st25r39xx 高性能 NFC 通用器件与 EMVCo 读卡器协议（SPI 模式）。

它已在 st25r3916 上验证通过；该系列的其他芯片可能完全支持，也可能不完全支持，目前尚未验证。

请注意，该 SPI 接口使用时钟极性 0 与时钟相位 1，并非默认设置。

详情：
https://www.st.com/resource/en/datasheet/st25r3916.pdf
''',
    },
    'de_DE': {
        'desc': 'Hochleistungs-NFC-Universalgerät und EMVCo-Leser, Protokoll.',
        'doc': '''
Dieser Decoder arbeitet auf dem SPI-Protokoll-Decoder und dekodiert das Protokoll des Hochleistungs-NFC-Universalgeräts und EMVCo-Lesers st25r39xx (SPI-Modus).

Er wurde erfolgreich mit dem st25r3916 getestet; andere Chips dieser Familie werden möglicherweise vollständig unterstützt, was jedoch nicht überprüft wurde.

Beachten Sie, dass die SPI-Schnittstelle Clock Polarity 0 und Clock Phase 1 verwendet, was nicht der Standardeinstellung entspricht.

Details:
https://www.st.com/resource/en/datasheet/st25r3916.pdf
''',
    },
    'ru_RU': {
        'desc': 'Протокол высокопроизводительного универсального NFC-устройства и считывателя EMVCo.',
        'doc': '''
Этот декодер работает поверх декодера протокола SPI и декодирует протокол высокопроизводительного универсального NFC-устройства и считывателя EMVCo st25r39xx (режим SPI).

Он успешно проверен на st25r3916; другие микросхемы этого семейства могут поддерживаться полностью или частично, но это не проверялось.

Обратите внимание: интерфейс SPI использует полярность тактового сигнала 0 и фазу 1, что не является настройкой по умолчанию.

Подробности:
https://www.st.com/resource/en/datasheet/st25r3916.pdf
''',
    },
    'es_MX': {
        'desc': 'Protocolo de dispositivo NFC universal de alto rendimiento y lector EMVCo.',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo SPI y decodifica el protocolo del dispositivo NFC universal de alto rendimiento y lector EMVCo st25r39xx (modo SPI).

Se ha probado con éxito con el st25r3916; es posible que otros chips de esta familia estén total o parcialmente admitidos, pero no se ha verificado.

Tenga en cuenta que la interfaz SPI usa polaridad de reloj 0 y fase de reloj 1, lo que no es la configuración predeterminada.

Detalles:
https://www.st.com/resource/en/datasheet/st25r3916.pdf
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
