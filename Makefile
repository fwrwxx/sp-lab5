IMAGE ?= stm32-build
USER_ID ?= $(shell id -u):$(shell id -g)

# Colima / Docker Desktop
export DOCKER_HOST ?= unix://$(HOME)/.colima/default/docker.sock

DOCKER_RUN = docker run --rm -v $(CURDIR):/workspace -w /workspace --user $(USER_ID) $(IMAGE)

.PHONY: build flash clean test coverage image

image:
	docker build -t $(IMAGE) -f docker/Dockerfile .

build:
	$(DOCKER_RUN) make -C firmware all

flash:
	$(DOCKER_RUN) make -C firmware flash

clean:
	$(DOCKER_RUN) make -C firmware clean

test:
	$(DOCKER_RUN) make -C firmware/tests run

coverage:
	$(DOCKER_RUN) sh -c "make -C firmware/tests coverage"