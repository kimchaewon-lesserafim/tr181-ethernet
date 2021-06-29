include ../makefile.inc

doc:
	mkdir -p ../output/xml/
	mkdir -p ../output/html/
	amxo-cg -Gxml,../output/xml ../odl/ethernet-manager.odl
	amxo-xml-to -x html -o output-dir=../output/html/ -o title="Ethernet TR181 Data Model" -o version=$(VERSION) -o sub-titel="Ethernet" ../output/xml/*.xml

clean:
	rm -rf ../output/html/
	rm -rf ../output/xml/

.PHONY: doc clean

