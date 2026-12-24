"""Builds web/cities.json: large cities with time zones, and each zone's rule as the clock needs it.
City data: GeoNames (geonames.org), CC BY 4.0, through the geonamescache package. Zone rules: IANA tz database."""
import geonamescache, json, importlib.resources, zoneinfo, sys
rules={}
for z in sorted(zoneinfo.available_timezones()):
    try: d=importlib.resources.files('tzdata.zoneinfo').joinpath(*z.split('/')).read_bytes()
    except (FileNotFoundError,IsADirectoryError): continue
    if d[:4]==b'TZif': rules[z]=d.rsplit(b'\n',2)[-2].decode()
G=geonamescache.GeonamesCache(min_city_population=15000); C=[c for c in G.get_cities().values() if c['timezone'] in rules]
caps={(k['capital'],i) for i,k in G.get_countries().items()}
C.sort(key=lambda c:-c['population']); keep=[]; n={}
for c in C:
    cc=c['countrycode']; n[cc]=n.get(cc,0)+1
    if c['population']>=250000 or n[cc]<=6 or (c['name'],cc) in caps: keep.append(c)
Z=sorted({c['timezone'] for c in keep}); out=dict(c=[[c['name'],c['countrycode'],round(c['latitude'],3),round(c['longitude'],3),Z.index(c['timezone'])] for c in keep],z=Z,t=rules)
json.dump(out,open(sys.argv[1],'w'),ensure_ascii=False,separators=(',',':')); print(len(keep),'cities',len(Z),'zones used',len(rules),'zone rules')
