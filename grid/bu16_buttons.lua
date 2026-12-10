-- BU16 <-> Workshop Computer (Grid firmware v1.5.8+)
-- Paste bu16_paste.lua (compact copy of this) into the BU16's SYSTEM element,
-- **Setup** event, as a Code block, then Store.
--
-- Buttons -> Computer : MIDI ch 1, Note 32+b (b = 0..15, row-major from top-left),
--                       velocity >0 press / 0 release. The BU16's default MIDI blocks
--                       send this; midi_auto_p1 pins the note to 32+b.
-- Computer -> LEDs    : MIDI ch 16, CC 64+b, 0 = off, 1 = red, 2 = orange (buttons 8-11:
--                       Mute 1, Mute 2, Reverse 1, Reverse 2)
-- Setup ran           : MIDI ch 16, CC 125 -> the Computer re-sends LEDs and drops held keys
--
-- Shift (button 15) + button 12 / 13 = previous / next Grid page. midi_auto_p1 runs on
-- every press and release, so it doubles as the button hook. Pages wrap round (4 pages).
-- page_load is used because page_next() does nothing and page_prev() doesn't exist on fw 1.5.8.
-- Buttons 8-11 have their led_color/led_value methods replaced with no-ops so their
-- Color blocks can't repaint them; the script paints them with the global functions.
--
N=function() end
function P(b,c) led_color(element[b]:led_index(),1,c>0 and 255 or 0,c==2 and 85 or 0,0) end
for b=8,11 do local x=element[b] x.led_color=N x.led_value=N led_value(x:led_index(),1,255) led_value(x:led_index(),2,0) P(b,0) end
midi_auto_p1=function(s) local e=s:element_index() if s:button_state()>0 and element[15]:button_state()>0 then if e==12 or e==13 then page_load((page_current()+e*2-21)%4) end end return 32+e end
rx_mode(0,3)
self.midirx_cb=function(s,h,d) local p=d[3] if d[1]==15 and d[2]==176 and p>=72 and p<=75 then P(p-64,d[4]) end end
midi_send(15,176,125,1)
