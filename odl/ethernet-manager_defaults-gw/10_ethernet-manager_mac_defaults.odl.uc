%populate {
{# Referencing upstream interface according to order in Board description file #}
{% UpstreamItfIdx = BDfn.getUpstreamInterfaceIndex();
if (UpstreamItfIdx >= 0 ) : %}
{% if (BD.Interfaces[UpstreamItfIdx].Type == "moca") : %}
    object 'Ethernet.Link.moca_wan' {
        parameter MACAddress = "$(BASEMACADDRESS)";
    }
{% else %}
    object 'Ethernet.Link.eth_wan' {
        parameter MACAddress = "$(BASEMACADDRESS)";
    }
{% endif;%}
{% endif;%}
    object 'Ethernet.Link.bridge_lan' {
        parameter MACAddress = "$(BASEMACADDRESS_PLUS_1)";
    }
    object 'Ethernet.Link.bridge_guest' {
        parameter MACAddress = "$(BASEMACADDRESS_PLUS_2)";
    }
    object 'Ethernet.Link.bridge_lcm' {
        parameter MACAddress = "$(BASEMACADDRESS_PLUS_3)";
    }
    {% for ( let Itf in BD.Interfaces ) : if ( Itf.Type == "xpon" ) : %}
    object 'Ethernet.Link.eth_xpon' {
        parameter MACAddress = "$(BASEMACADDRESS_PLUS_4)";
    }
    {% endif; endfor; %}
}
