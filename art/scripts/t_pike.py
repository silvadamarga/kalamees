from pix import Canvas, P
from pike import pike
from fish import perch
cv = Canvas(w=320, h=120)
cv.a[:] = P['Q2']
pike(cv, 10, 30, 120)
pike(cv, 150, 30, 70, facing=-1)
pike(cv, 240, 30, 40)
perch(cv, 240, 80, 40)
pike(cv, 20, 90, 28, dim=True)
pike(cv, 80, 90, 50, facing=1)
cv.save('out/t_pike.png')
from PIL import Image
Image.open('out/t_pike.png').resize((960,360),Image.NEAREST).save('/tmp/tp.png')
