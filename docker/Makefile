
DOCKER_COMPOSE = docker-compose
#VERSION = rh-6.10
VERSION = llvm-15

all: build

build:
	$(DOCKER_COMPOSE) up  --remove-orphans --no-start

push:
	$(DOCKER_COMPOSE) push $(VERSION)

run:
	$(DOCKER_COMPOSE) run dev-$(VERSION)

.PHONY: build run push all
