%populate {
    object Ethernet.Interface {
{%	for ( let Itf in BD.Interfaces ) : if ( Itf.Type == "ethernet" ) : %}
        instance add(Alias = "{{Itf.Alias}}", Name = "{{Itf.Name}}") {
            parameter Enable = "true";
            {% if (Itf.Upstream) : %}
            parameter Upstream = "true";
            {% endif %}
            {% if (Itf.Description) : %}
            parameter "${prefix_}Description" = "{{ Itf.Description }}";
            {% endif %}
        }
{% endif; endfor; %}
    }
}
