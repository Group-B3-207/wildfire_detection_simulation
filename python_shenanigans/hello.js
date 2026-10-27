

class Fire {
  constructor(x, y, radius) {
    this.x = x;
    this.y = y;
    this.radius = radius;
  }
  spread(){
    if (this.radius < 5) {
        this.radius += 0.5;        
        console.log('radius is now ' + this.radius);
    }   else {
        //make new fire 10 away
        //sleep mode
    }
    
    return this.radius;
  }
}

const wildfire = new Fire(25, 30, 5);

wildfire.spread();
