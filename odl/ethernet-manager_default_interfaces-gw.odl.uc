%populate {
    object Ethernet.Interface {
{%	for ( let Itf in BD.Interfaces ) : if ( Itf.Type == "ethernet" ) : %}
        instance add(Alias = "{{Itf.Alias}}", Name = "{{Itf.Name}}") {
            parameter Enable = "true";
            {{ BDfn.printConditional(Itf.Upstream, "parameter Upstream = \"true\";" ) }} 
        }
{% endif; endfor; %}
    }
}
