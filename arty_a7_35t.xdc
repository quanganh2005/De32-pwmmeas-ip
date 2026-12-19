## Pmod Header JA - Arty A7-35T (Cam 1 day jumper noi JA1 <-> JA2)
set_property -dict { PACKAGE_PIN G13   IOSTANDARD LVCMOS33 } [get_ports { pwm_gen_out }]; # JA1
set_property -dict { PACKAGE_PIN B11   IOSTANDARD LVCMOS33 } [get_ports { pwm_meas_in }]; # JA2