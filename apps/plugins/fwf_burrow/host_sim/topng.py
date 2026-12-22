import sys
from PIL import Image
for p in sys.argv[1:]:
    Image.open(p).resize((384,480),Image.NEAREST).save(p[:-4]+'.png')
