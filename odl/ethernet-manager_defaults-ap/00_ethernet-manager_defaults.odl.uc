%populate {
    object Ethernet.Link {
        instance add (Alias = "link_lo", Name = "lo") {
            parameter Enable = "true";
        }
{# Creates lan bridge link. Management port is always the first one #} 
        instance add ("bridge_lan", Name = "{{BD.Bridges.Lan.Name}}") {
            parameter Enable = "true";
            parameter LowerLayers = "Device.Bridging.Bridge.1.Port.1.";
            parameter MACAddress = "$(BASEMACADDRESS_PLUS_1)";
        }
{# Creates guest bridge link. Management port is always the first one #} 
        instance add ("bridge_guest", Name = "{{BD.Bridges.Guest.Name}}") {
            parameter Enable = "true";
            parameter LowerLayers = "Device.Bridging.Bridge.2.Port.1.";
            parameter MACAddress = "$(BASEMACADDRESS_PLUS_2)";
        }
    }
}
