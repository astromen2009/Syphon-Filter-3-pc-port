@echo off
rem Syphon Filter 3 - PC: junta los archivos sueltos en los dos paquetes de datos, junto al juego.
rem   idiomas.pak  textos_*.pak, voces_*.pak, videos_es_*.pak y videos_propios\*.wav
rem   data.pak     las carpetas armas, personajes, sonidos, voces_propias, videos_propios (.mpg), mj y sala_mapas
rem Los busca junto al juego o hasta tres carpetas mas arriba. Lo que no este suelto sale de los .pak que ya tengas.
rem Packs the loose files into idiomas.pak and data.pak, next to the game.
"%~dp0sf3_nativo.exe" --crear-paks
