all: build maester

build:
	mkdir -p build

build/maester.o: src/maester/maester.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/envoy.o: src/maester/commands/envoy.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/commands.o: src/maester/commands.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/config.o: src/persistance/config.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/network.o: src/network/network.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/util.o: src/utils/util.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/list.o: src/maester/commands/list.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/pledge.o: src/maester/commands/pledge.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/trade.o: src/maester/commands/trade.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/client.o: src/network/client.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/server.o: src/network/server.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

build/frame.o: src/network/frame.c | build
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network -c $< -o $@

maester: build/network.o build/client.o build/server.o build/frame.o build/util.o build/config.o build/list.o build/pledge.o build/trade.o build/envoy.o build/commands.o build/maester.o
	gcc -Wall -Wextra -I src/maester -I src/persistance -I src/utils -I src/maester/commands -I src/network build/network.o build/client.o build/server.o build/frame.o build/util.o build/config.o build/list.o build/pledge.o build/trade.o build/envoy.o build/commands.o build/maester.o -o maester

run: maester
	./maester ./data/targaryen.dat ./data/targaryen/targaryen_stock.db

run1: maester
	./maester ./data/stark.dat ./data/stark/stark_stock.db

run2: maester
	./maester ./data/dustin.dat ./data/dustin/dustin_stock.db

run3: maester
	./maester ./data/velaryon.dat ./data/velaryon/velaryon_stock.db

run4: maester
	./maester ./data/blackwood.dat ./data/blackwood/blackwood_stock.db

valgrind: maester
	valgrind --leak-check=full --track-fds=yes --show-reachable=yes --track-origins=yes ./maester ./data/targaryen.dat ./data/targaryen/targaryen_stock.db

valgrind1: maester
	valgrind --leak-check=full --track-fds=yes --show-reachable=yes --track-origins=yes ./maester ./data/stark.dat ./data/stark/stark_stock.db

valgrind2: maester
	valgrind --leak-check=full --track-fds=yes --show-reachable=yes --track-origins=yes ./maester ./data/dustin.dat ./data/dustin/dustin_stock.db

valgrind3: maester
	valgrind --leak-check=full --track-fds=yes --show-reachable=yes --track-origins=yes ./maester ./data/velaryon.dat ./data/velaryon/velaryon_stock.db

valgrind4: maester
	valgrind --leak-check=full --track-fds=yes --show-reachable=yes --track-origins=yes ./maester ./data/blackwood.dat ./data/blackwood/blackwood_stock.db

clean:
	rm -rf build maester