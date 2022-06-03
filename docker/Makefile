
DOCKER_COMPOSE = docker-compose
#VERSION = rh-6.10
VERSION = ubuntu-22.04

all: build

build:
	$(DOCKER_COMPOSE) up  --remove-orphans --no-start

push:
	$(DOCKER_COMPOSE) push base-$(VERSION)

run:
	$(DOCKER_COMPOSE) run dev-$(VERSION)

.PHONY: build run push all
