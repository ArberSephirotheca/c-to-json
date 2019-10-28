DOCKER = time docker
IMAGE = registry.gitlab.com/cogumbreiro/c-to-json/clang9
VERSION = 4066978

all: build

build:
	$(DOCKER) build --build-arg VERSION=$(VERSION) -f docker/Dockerfile -t $(IMAGE):$(VERSION) .

base-build:
	$(DOCKER) build --build-arg VERSION=$(VERSION) -f docker/Dockerfile.base -t c-to-json-base .

dev-build:
	$(DOCKER) build --build-arg VERSION=$(VERSION) -f docker/Dockerfile.dev -t c-to-json .

run:
	$(DOCKER) run -v $(PWD):/out --env VERSION=$(VERSION) -it --rm $(IMAGE):$(VERSION)

dev-run:
	$(DOCKER) run -it --rm c-to-json

push:
#	$(DOCKER) tag  $(IMAGE)
	$(DOCKER) push $(IMAGE):$(VERSION)

.PHONY: build run test all
