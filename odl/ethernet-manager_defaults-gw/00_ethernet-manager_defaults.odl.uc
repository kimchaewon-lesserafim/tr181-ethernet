%populate {
    object Ethernet.Link {
        instance add (Alias = "link_lo", Name = "lo") {
            parameter Enable = "true";
        }
{# Referencing upstream interface according to order in Board description file #}
{% UpstreamItfIdx = BDfn.getUpstreamInterfaceIndex();
if (UpstreamItfIdx >= 0 ) : %}
        instance add ("eth_wan", Name = "{{BD.Interfaces[UpstreamItfIdx].Name}}") {
            parameter Enable = "true";
            parameter LowerLayers = "Device.Ethernet.Interface.{{UpstreamItfIdx + 1}}.";
            parameter MACAddress = "$(BASEMACADDRESS)";
        }
{% endif;%}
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
{# Creates lcm bridge link. Management port is always the first one #} 
        instance add ("bridge_lcm", Name = "{{BD.Bridges.Lcm.Name}}") {
            parameter Enable = "true";
            parameter LowerLayers = "Device.Bridging.Bridge.3.Port.1.";
            parameter MACAddress = "$(BASEMACADDRESS_PLUS_3)";
        }
        {% for ( let Itf in BD.Interfaces ) : if ( Itf.Type == "xpon" ) : %}
        instance add ("eth_xpon", Name = {{Itf.Name}}) {
            parameter Enable = "true";
            parameter LowerLayers = "Device.XPON.ONU.1.EthernetUNI.1.";
            parameter MACAddress = "$(BASEMACADDRESS_PLUS_4)";
        }
        {% endif; endfor; %}
    }
}
