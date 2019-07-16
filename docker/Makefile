DOCKER = docker
IMAGE = registry.gitlab.com/cogumbreiro/c-to-json/clang9
VERSION = 4066978

all: build

build:
	$(DOCKER) build --build-arg VERSION=$(VERSION) -f docker/Dockerfile -t $(IMAGE):$(VERSION) .

dev-build:
	$(DOCKER) build --build-arg VERSION=$(VERSION) -f docker/Dockerfile.dev -t c-to-json .

run:
	$(DOCKER) run -it --rm $(IMAGE)

dev-run:
	$(DOCKER) run -it --rm c-to-json

push:
	$(DOCKER) push $(IMAGE):$(VERSION)

.PHONY: build run test all

