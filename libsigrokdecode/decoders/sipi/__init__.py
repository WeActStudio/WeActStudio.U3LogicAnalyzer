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
        'desc': 'Serial Inter-Processor Interface (SIPI) aka Zipwire, aka HSSL',
        'longname': 'NXP SIPI interface',
        'doc': '''
The Serial Inter-Processor Interface (SIPI) is a higher-level protocol that runs
over the LFAST physical interface. Together, they form the NXP Zipwire interface.

The SIPI interface is also provided by Infineon as HSST, using HSCT for transport.

For details see https://www.nxp.com/docs/en/application-note/AN5134.pdf and
https://hitex.co.uk/fileadmin/uk-files/downloads/ShieldBuddy/tc27xD_um_v2.2.pdf
''',
    },
    'zh_CN': {
        'desc': '串行处理器间接口（SIPI），又称 Zipwire 或 HSSL。',
        'longname': 'NXP SIPI 接口',
        'doc': '''
串行处理器间接口（SIPI）是一种运行在 LFAST 物理接口之上的高层协议，二者共同构成 NXP 的 Zipwire 接口。

Infineon 也提供这种 SIPI 接口，名称为 HSST，传输层使用 HSCT。

详情参见 https://www.nxp.com/docs/en/application-note/AN5134.pdf 与 https://hitex.co.uk/fileadmin/uk-files/downloads/ShieldBuddy/tc27xD_um_v2.2.pdf
''',
    },
    'de_DE': {
        'desc': 'Serial Inter-Processor Interface (SIPI), auch Zipwire bzw. HSSL.',
        'longname': 'NXP-SIPI-Schnittstelle',
        'doc': '''
Das Serial Inter-Processor Interface (SIPI) ist ein übergeordnetes Protokoll, das auf der physischen LFAST-Schnittstelle läuft. Zusammen bilden beide die Zipwire-Schnittstelle von NXP.

Die SIPI-Schnittstelle bietet Infineon auch als HSST an, mit HSCT als Transport.

Details unter https://www.nxp.com/docs/en/application-note/AN5134.pdf und https://hitex.co.uk/fileadmin/uk-files/downloads/ShieldBuddy/tc27xD_um_v2.2.pdf
''',
    },
    'ru_RU': {
        'desc': 'Интерфейс межпроцессорной последовательной связи (SIPI), он же Zipwire и HSSL.',
        'longname': 'интерфейс NXP SIPI',
        'doc': '''
Serial Inter-Processor Interface (SIPI) — протокол верхнего уровня, работающий поверх физического интерфейса LFAST. Вместе они образуют интерфейс Zipwire компании NXP.

Infineon также предлагает этот интерфейс SIPI под названием HSST, используя HSCT в качестве транспорта.

Подробности см. на https://www.nxp.com/docs/en/application-note/AN5134.pdf и https://hitex.co.uk/fileadmin/uk-files/downloads/ShieldBuddy/tc27xD_um_v2.2.pdf
''',
    },
    'es_MX': {
        'desc': 'Interfaz serie entre procesadores (SIPI), también conocida como Zipwire o HSSL.',
        'longname': 'interfaz NXP SIPI',
        'doc': '''
La Serial Inter-Processor Interface (SIPI) es un protocolo de nivel superior que se ejecuta sobre la interfaz física LFAST. Juntas forman la interfaz Zipwire de NXP.

Infineon también ofrece esta interfaz SIPI con el nombre HSST, usando HSCT como transporte.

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
