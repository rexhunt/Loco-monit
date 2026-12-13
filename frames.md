# General Notes
Draft list of frame identifiers and other details to start planning
Note, lower frame ID = Higher priority
Standard ID is 11 bits long = max 2047
Extended ID is 29 bits long = max 536 870 911

Data field is 8 bytes long

# Standard scaling factors
Temperature - 4 bits, 0xFFFF is error, 1 byte = 1C, 50C neg offset, divide by 10 = -50.00 to 605.35C

# Loco parameters

This is a list of the different parameters that might be needed for each class of engine this can go in

# 47 Class	                49 Class	620	900
Loco Class			                    Header Tank PRessure 1 & 2
Engine RPM			
Turbo 1 RPM			
Turbo 2 RPM			
Oil pressure			
Oil Temperature			
Coolant Temperature		
Coolant Pressure?		
Intake temp Bank 1		
Intake Temp bank 2		
Battery Voltage			
Aux Charge Current		
Fan RPM				
Fan Oil Pressure		
Compressor RPM			
Compressor Oil Pressure		
Hydraulic Oil Temperature	
Hydraulic Suction Pressure	
Main res pressure		
BP Pressure			
3P Pressure
4P Pressure
Ground Relay state
MU Pin state (27? pins)
Horn State
TM1 Current
TM2 Current
TM3 Current
TM4 Current
TM5 Current
TM6 Current
Generator voltage
Excitation voltage/current
Transition State
Vigo Ack
Vigo Suppressed
Vigo Penalty



# ID List
Testing ID's:
- 0x1 - 0xF     internal commands
- 0x10          Coolant Temp
- 0x11          Oil Temp
- 0x12          Oil Pressure
