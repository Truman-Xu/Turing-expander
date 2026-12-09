-- PO16 <-> Workshop Computer "Turing Volts" protocol  (Grid firmware v1.5.8+)
-- Paste po16_paste.lua (compact copy of this) into the PO16's SYSTEM element,
-- **Setup** event, as a Code block, then Store.
--
-- Pots  -> Computer : MIDI ch 1,  CC 32+v, value 0-127
-- Computer -> LEDs  : MIDI ch 16, CC v, pot v's state S[v]:
--                       0   = outside the loop  -> dark
--                       1   = in the loop       -> white, fixed 10 % brightness
--                       127 = bit active        -> red,    25-100 % brightness from the pot position
-- Computer -> dump  : MIDI ch 16, CC 127   -> every pot re-sends its value
-- v = visual pot position 0..15, row-major from top-left, whatever the rotation.
--
-- U(v) repaints pot v (layer 1 only; layer 2 is kept at 0). It runs when the state
-- changes and on every turn: midi_auto_p1 is called by each pot's MIDI block, so it
-- doubles as the "pot moved" hook.
-- Each pot's own led_color/led_value methods are replaced with no-ops, so the pot's
-- Color block (which also runs on every turn) can't repaint it.
--
-- rx_mode(type, mask): mask bits are 1 = forward from USB, 2 = handle external
-- (host) MIDI in Lua, 4 = handle internal. 3 is needed for midirx_cb to fire.
--
R=module_rotation()
function V(e) local r,c=e//4,e%4 for _=1,R do r,c=c,3-r end return r*4+c end
N=function() end S={} E={}
function U(v) local x=element[E[v]] local s=S[v] local w=s==1 and 26 or 0 led_color(x:led_index(),1,s==127 and 64+x:potmeter_value()*3//2 or w,w,w) end
function C() for e=0,15 do local x=element[e] x.led_color=N x.led_value=N led_value(x:led_index(),1,255) U(V(e)) end end
for e=0,15 do E[V(e)]=e end C()
midi_auto_ch=function(s) return 0 end
midi_auto_cmd=function(s) return 176 end
midi_auto_p1=function(s) local v=V(s:element_index()) U(v) return 32+v end
rx_mode(0,3)
self.midirx_cb=function(s,h,d)
local p,v=d[3],d[4]
if d[1]~=15 or d[2]~=176 then
elseif p<16 then S[p]=v U(p)
elseif p==127 then C() for e=0,15 do midi_send(0,176,32+V(e),element[e]:potmeter_value()) end end
end
midi_send(15,176,125,1)
