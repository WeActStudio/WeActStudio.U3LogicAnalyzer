##
## This file is part of the libsigrokdecode project.
##
## Copyright (C) 2014 Bart de Waal <bart@waalamo.com>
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
        'desc': 'Modbus RTU protocol for industrial applications.',
        'longname': 'Modbus RTU over RS232/RS485',
        'doc': '''
This decoder stacks on top of the 'uart' PD and decodes Modbus RTU,
a protocol with a single a client and one or more servers.

The RX channel will be checked for both client->server and server->client
communication, the TX channel only for client->server.
''',
    },
    'zh_CN': {
        'desc': '面向工业应用的 Modbus RTU 协议。',
        'longname': '基于 RS232/RS485 的 Modbus RTU',
        'doc': '''
本解码器叠加在「uart」协议解码器之上，用于解码 Modbus RTU 协议，该协议由一个客户端与一个或多个服务端组成。

RX 通道会同时检查客户端到服务端、服务端到客户端的通信，TX 通道只检查客户端到服务端。
''',
    },
    'de_DE': {
        'desc': 'Modbus-RTU-Protokoll für industrielle Anwendungen.',
        'longname': 'Modbus RTU über RS232/RS485',
        'doc': '''
Dieser Decoder arbeitet auf dem 'uart'-Protokoll-Decoder und dekodiert Modbus RTU, ein Protokoll mit einem Client und einem oder mehreren Servern.

Der RX-Kanal wird sowohl auf die Kommunikation Client zu Server als auch Server zu Client geprüft, der TX-Kanal nur auf Client zu Server.
''',
    },
    'ru_RU': {
        'desc': 'Протокол Modbus RTU для промышленных применений.',
        'longname': 'Modbus RTU поверх RS232/RS485',
        'doc': '''
Этот декодер работает поверх декодера протокола «uart» и декодирует Modbus RTU — протокол с одним клиентом и одним или несколькими серверами.

Канал RX проверяется как для обмена «клиент → сервер», так и для «сервер → клиент»; канал TX — только для «клиент → сервер».
''',
    },
    'es_MX': {
        'desc': 'Protocolo Modbus RTU para aplicaciones industriales.',
        'longname': 'Modbus RTU sobre RS232/RS485',
        'doc': '''
Este decodificador se apila sobre el decodificador de protocolo «uart» y decodifica Modbus RTU, un protocolo con un cliente y uno o varios servidores.

El canal RX se comprueba tanto para la comunicación cliente a servidor como servidor a cliente; el canal TX solo para cliente a servidor.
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
