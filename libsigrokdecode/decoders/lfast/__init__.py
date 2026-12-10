##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2020 Soeren Apel <soeren@apelpie.net>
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
        'desc': 'Differential high-speed P2P interface',
        'longname': 'NXP LFAST interface',
        'doc': '''
LFAST is a physical communication interface used mainly by the NXP Zipwire
interface. It's a framed asynchronous serial interface using differential
TX/RX pairs, capable of data rates of up to 320 MBit/s.

This interface is also provided by Infineon as HSCT.

As with most differential signals, it's sufficient to measure TXP or RXP, no
need for a differential probe. The REFCLK used by the hardware isn't needed by
this protocol decoder either.

For details see https://www.nxp.com/docs/en/application-note/AN5134.pdf and
https://hitex.co.uk/fileadmin/uk-files/downloads/ShieldBuddy/tc27xD_um_v2.2.pdf
''',
    },
    'zh_CN': {
        'desc': '差分高速点对点接口。',
        'longname': 'NXP LFAST 接口',
        'doc': '''
LFAST 是一种物理通信接口，主要由 NXP 的 Zipwire 接口使用。它是采用差分 TX/RX 对的成帧异步串行接口，数据速率最高可达 320 Mbit/s。

Infineon 也以 HSCT 的名称提供这种接口。

与大多数差分信号一样，只需测量 TXP 或 RXP，无需差分探头。本协议解码器也不需要硬件所使用的 REFCLK。

详情参见 https://www.nxp.com/docs/en/application-note/AN5134.pdf 与 https://hitex.co.uk/fileadmin/uk-files/downloads/ShieldBuddy/tc27xD_um_v2.2.pdf
''',
    },
    'de_DE': {
        'desc': 'Differentielle Hochgeschwindigkeits-P2P-Schnittstelle.',
        'longname': 'NXP-LFAST-Schnittstelle',
        'doc': '''
LFAST ist eine physische Kommunikationsschnittstelle, die vor allem von der Zipwire-Schnittstelle von NXP genutzt wird. Sie ist eine gerahmte asynchrone serielle Schnittstelle mit differentiellen TX/RX-Paaren und erreicht Datenraten bis 320 MBit/s.

Infineon bietet diese Schnittstelle ebenfalls unter dem Namen HSCT an.

Wie bei den meisten differentiellen Signalen genügt die Messung von TXP oder RXP; eine Differenzsonde ist nicht erforderlich. Auch der REFCLK der Hardware wird von diesem Protokoll-Decoder nicht benötigt.

Details unter https://www.nxp.com/docs/en/application-note/AN5134.pdf und https://hitex.co.uk/fileadmin/uk-files/downloads/ShieldBuddy/tc27xD_um_v2.2.pdf
''',
    },
    'ru_RU': {
        'desc': 'Дифференциальный высокоскоростной интерфейс «точка-точка».',
        'longname': 'интерфейс NXP LFAST',
        'doc': '''
LFAST — физический интерфейс связи, который в основном используется интерфейсом Zipwire компании NXP. Это кадрированный асинхронный последовательный интерфейс с дифференциальными парами TX/RX, обеспечивающий скорость передачи данных до 320 Мбит/с.

Infineon также предлагает этот интерфейс под названием HSCT.

Как и для большинства дифференциальных сигналов, достаточно измерять TXP или RXP — дифференциальный пробник не нужен. Тактовый сигнал REFCLK, используемый аппаратурой, этому декодеру протокола также не требуется.

Подробности см. на https://www.nxp.com/docs/en/application-note/AN5134.pdf и https://hitex.co.uk/fileadmin/uk-files/downloads/ShieldBuddy/tc27xD_um_v2.2.pdf
''',
    },
    'es_MX': {
        'desc': 'Interfaz diferencial de alta velocidad punto a punto.',
        'longname': 'interfaz NXP LFAST',
        'doc': '''
LFAST es una interfaz física de comunicaciones que utiliza principalmente la interfaz Zipwire de NXP. Es una interfaz serie asíncrona con tramas que emplea pares diferenciales TX/RX y alcanza velocidades de hasta 320 Mbit/s.

Infineon también ofrece esta interfaz con el nombre HSCT.

Como ocurre con la mayoría de las señales diferenciales, basta con medir TXP o RXP; no se necesita una sonda diferencial. Este decodificador de protocolo tampoco requiere la señal REFCLK que usa el hardware.

Para más detalles, véanse https://www.nxp.com/docs/en/application-note/AN5134.pdf y https://hitex.co.uk/fileadmin/uk-files/downloads/ShieldBuddy/tc27xD_um_v2.2.pdf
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
