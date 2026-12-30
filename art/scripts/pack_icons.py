"""Pictures of what had none, for the pack: art/png/i_*.png. The letters are tones; k is the outline, . nothing."""
import os
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
RED = {'R': 'ce523a', 'r': '8e3426'}
SHAFT = {'L': 'b88a58', 'M': '7e5a38'}
ARROW = ['kkkk......kk...', 'kRRRkkkkkkkWkk.', '.kRrLLLLLLLWWWk', '.krrMMMMMMMwwwk', 'krrrkkkkkkkwkk.', 'kkkk......kk...']
ICONS = {
    'i_meal': ({'L': 'd2ac78', 'M': 'b08c60', 'D': '846240', 'W': 'f0ead8', 'w': 'd8ccb0', **RED},
               ['...kkkkk...', '..kLMLMDk..', '...kRRrk...', '..kLMMDkk..', '.kLLMMMDDk.', 'kLWWMMMWWDk', 'kLMWWWWWMDk', 'kLWWwwwWWDk', 'kMLMMMMMDDk', '.kDDDDDDDk.', '..kkkkkkk..']),
    'i_ore': ({'L': '86848e', 'M': '5e5c68', 'D': '403e4a', 'W': 'f0f6ff', 'w': 'a8b8d0'},
              ['...kkkkkk....', '..kLLMMMkk...', '.kLWwMMMMDkk.', 'kLLwMMWwMMDDk', 'kLMMMMwMMMDDk', 'kMMWwMMMWwDDk', 'kDMwMMMMMDDDk', '.kDDMMDDDDDk.', '..kkkkkkkkk..']),
    'i_bar': ({'L': 'c6d2e4', 'M': '96a4ba', 'D': '5e6a80', 'W': 'f4f8ff'},
              ['...kkkkkkkk...', '..kWWWWWWWWk..', '.kWLLLLLLLLMk.', '.kLLLLLLLLLMk.', 'kMMMMMMMMMMDDk', 'kMMWWMMMMMMDDk', 'kDDDDDDDDDDDDk', '.kkkkkkkkkkkk.']),
    'i_iron': ({'L': '8a8078', 'M': '625a58', 'D': '3e383c', 'W': 'b8aca0'},
               ['...kkkkkkkk...', '..kWWWWWWWWk..', '.kWLLLLLLLLMk.', '.kLLLLLLLLLMk.', 'kMMMMMMMMMMDDk', 'kMMWWMMMMMMDDk', 'kDDDDDDDDDDDDk', '.kkkkkkkkkkkk.']),
    'i_cord': ({'L': 'dcb478', 'M': 'b48a52', 'D': '7e5a34'},
               ['...kkkkkkk...', '.kkLMLMLMLkk.', 'kLMDkkkkkMLDk', 'kMLk.....kLDk', 'kLMDkkkkkMLDk', 'kkLMLMLMLMDkk', 'kLkDMDMDMDkDk', 'kMLkkkkkkkLDk', '.kLMLMLMLMDk.', '..kkkkkkkkkMk', '..........kk.']),
    'i_fibre': ({'L': 'c8cc80', 'M': '98a054', 'D': '687038', **RED},
                ['.kk.kk.kk..', 'kLMkLMkLMk.', 'kMLkMLkMLk.', '.kMLkMLkDk.', '.kLMLMLMDk.', '..kMLMLDk..', '..kRRRrrk..', '..kMLMLDk..', '.kLMLMLMDk.', '.kMLkMLkDk.', 'kLMkLMkLMk.', '.kk.kk.kk..']),
    'i_arrow': ({**SHAFT, **RED, 'W': 'c4cad4', 'w': '7c828e'}, ARROW),
    'i_tip': ({**SHAFT, 'R': '8eacd4', 'r': '54709c', 'W': 'ffffff', 'w': 'b4cce8'}, ARROW),
    'i_head': ({**SHAFT, 'R': 'd8ccb0', 'r': '9a8c74', 'W': '8a8078', 'w': '4e484a'}, ARROW),
    'i_hammer': ({'L': '9aa4b4', 'M': '6c7688', 'D': '444c5c', 'W': 'dce4f0', 'R': 'b88a58', 'r': '7e5a38'},
                 ['.kkkkkkkkkkkkkkkk.', 'kWWWWWWWWWWWWWWWkk', 'kWLLLLLLLLLLLLLLMk', 'kLLLLLLLLLLLLLLLMk', 'kLMMMMMMMMMMMMMMDk', 'kMMMMMMMMMMMMMMMDk', 'kMDDDDDDDDDDDDDDDk', '.kkkkkkRRrkkkkkkk.']
                 + ['......kRRrk.......'] * 11 + ['......krrrk.......', '.......kkk........']),
    'i_fat': ({'L': 'f0b0a4', 'M': 'd4847c', 'D': '9c5450', 'R': 'b86058'},
              ['.......kkkk..', '.kk...kLLLLk.', 'kLLkkkLMMMMLk', 'kLMLLLMMkkMMk', 'kMMRRMMk.kMMk', '.kDRRDk..kMDk', '..kkkk...kDk.', '..........k..']),
}
for name, (tone, rows) in ICONS.items():
    im = Image.new('RGBA', (max(map(len, rows)), len(rows)))
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            if c != '.':
                im.putpixel((x, y), tuple(bytes.fromhex('0b1020' if c == 'k' else tone[c])) + (255,))
    im.save(os.path.join(OUT, name + '.png'))
