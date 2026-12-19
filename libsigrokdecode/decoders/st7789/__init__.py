'''
This decoder decodes the Sitronix ST7789 TFT controller protocol.

Details: https://www.newhavendisplay.com/appnotes/datasheets/LCDs/ST7789V.pdf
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
        'desc': 'Sitronix ST7789 TFT controller protocol.',
        'longname': 'Sitronix ST7789',
        'doc': '''This decoder decodes the Sitronix ST7789 TFT controller protocol.

Details: https://www.newhavendisplay.com/appnotes/datasheets/LCDs/ST7789V.pdf''',
    },
    'zh_CN': {
        'desc': 'Sitronix ST7789 TFT 控制器协议。',
        'longname': 'Sitronix ST7789',
        'doc': '''本解码器解析 Sitronix ST7789 TFT 控制器的协议。

参考：https://www.newhavendisplay.com/appnotes/datasheets/LCDs/ST7789V.pdf''',
    },
    'de_DE': {
        'desc': 'Protokoll des Sitronix-ST7789-TFT-Controllers.',
        'longname': 'Sitronix ST7789',
        'doc': '''Dieser Decoder decodiert das Protokoll des Sitronix-ST7789-TFT-Controllers.

Details: https://www.newhavendisplay.com/appnotes/datasheets/LCDs/ST7789V.pdf''',
    },
    'es_MX': {
        'desc': 'Protocolo del controlador TFT Sitronix ST7789.',
        'longname': 'Sitronix ST7789',
        'doc': '''Este decodificador decodifica el protocolo del controlador TFT Sitronix
ST7789.

Referencia: https://www.newhavendisplay.com/appnotes/datasheets/LCDs/ST7789V.pdf''',
    },
    'ru_RU': {
        'desc': 'Протокол TFT-контроллера Sitronix ST7789.',
        'longname': 'Sitronix ST7789',
        'doc': '''Этот декодер разбирает протокол TFT-контроллера Sitronix ST7789.

Подробности: https://www.newhavendisplay.com/appnotes/datasheets/LCDs/ST7789V.pdf''',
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
