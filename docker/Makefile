
DOCKER_COMPOSE = docker-compose

all: build

build:
	$(DOCKER_COMPOSE) up  --remove-orphans --no-start

push:
	$(DOCKER_COMPOSE) push base-rh-6.10

run:
	$(DOCKER_COMPOSE) run dev-rh-6.10

.PHONY: build run push all
