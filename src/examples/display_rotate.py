from microbit import *

# A rotates the display by a quarter turn. B scrolls text, which is
# rotated too. get_pixel() and set_pixel() are not affected.
angle = 0
display.show(Image.ARROW_NW)
while True:
    if button_a.was_pressed():
        angle = (angle + 90) % 360
        display.rotate(angle)
        print("rotation", angle, "top left pixel", display.get_pixel(0, 0))
    if button_b.was_pressed():
        display.scroll("Hello")
        display.show(Image.ARROW_NW)
    sleep(100)
