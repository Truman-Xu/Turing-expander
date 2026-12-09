-- PO16 <-> Workshop Computer "Turing Volts" protocol  (Grid firmware v1.5.8+)
-- Paste po16_paste.lua (compact copy of this) into the PO16's SYSTEM element,
-- **Setup** event, as a Code block, then Store.
--
-- Pots  -> Computer : MIDI ch 1,  CC 32+v, value 0-127
-- Computer -> LEDs  : MIDI ch 16, CC v,    0 = off, >0 = red (layer 2)
-- Computer -> dump  : MIDI ch 16, CC 127   -> every pot re-sends its value
-- Computer -> ping  : MIDI ch 16, CC 126   -> reply ch 16 CC 126 = B*8+R
-- v = visual pot position 0..15, row-major from top-left, whatever the rotation.
-- Layer 1 (pot value) is set to black, so a pot is dark unless its bit is active (full red).
-- Each pot's own led_color/led_value methods are replaced with no-ops, so the
-- pot's Color block (which runs on every turn) can't relight it from its position.
--
-- rx_mode(type, mask): mask bits are 1 = forward from USB, 2 = handle external
-- (host) MIDI in Lua, 4 = handle internal. 3 is needed for midirx_cb to fire.
--
B=element[0] and 0 or 1 R=module_rotation() L=2
function X(e) return element[e+B] end
function V(e) local r,c=e//4,e%4 for _=1,R do r,c=c,3-r end return r*4+c end
N=function() end
function C() for e=0,15 do local x=X(e) x.led_color=N x.led_value=N local l=x:led_index() led_color(l,1,0,0,0) led_color(l,L,255,0,0) end end
E={} for e=0,15 do E[V(e)]=e led_value(X(e):led_index(),L,0) end C()
midi_auto_ch=function(s) return 0 end
midi_auto_cmd=function(s) return 176 end
midi_auto_p1=function(s) return 32+V(s:element_index()) end
rx_mode(0,3)
self.midirx_cb=function(s,h,d)
if d[1]~=15 or d[2]~=176 then return end
local p,v=d[3],d[4]
if p<16 then led_value(X(E[p]):led_index(),L,v>0 and 255 or 0)
elseif p==127 then C() for e=0,15 do midi_send(0,176,32+V(e),X(e):potmeter_value()) end
elseif p==126 then midi_send(15,176,126,B*8+R) end
end
midi_send(15,176,125,1)
